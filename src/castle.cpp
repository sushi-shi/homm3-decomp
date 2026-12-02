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
DATA(0x0066cf98) unsigned char g_townSpecStructScreen[TOWN_TYPE_COUNT][CASTLE_HALL_SLOT_COUNT] = {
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
DATA(0x0066d03c) unsigned char g_numOfTownSpecStrScreen[TOWN_TYPE_COUNT] = { 16, 17, 18, 18, 18, 18, 18, 17, 17 };

// File-local working state used by the hall page. All later references in
// this function are relocations to these two bases plus source-array
// addends, rather than independent globals.
DATA(0x00694e60)
static heroWindow* g_castleWindow;
DATA(0x00694e70)
static unsigned char g_castleBuildOrder[CASTLE_HALL_SLOT_COUNT];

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
const char* getBuildingName(int townType, int buildingId)
{
    if (buildingId < BUILDING_ID_TOWN_FIRST) {
        if (buildingId == BUILDING_ID_DWELLING)
            return g_specialBuildingNames[townType][10];
        return g_neutralBuildingNames[buildingId];
    }
    if (buildingId < BUILDING_ID_UPGRADE_FIRST)
        return g_specialBuildingNames[townType][buildingId - BUILDING_ID_TOWN_FIRST];
    return g_dwellingNames[townType][buildingId - BUILDING_ID_UPGRADE_FIRST];
}

VA(0x00461130, 0x5C)
DC_ADDRESS(0x05c228, 0x50)
MAC_ADDRESS(0x06ca20, 0x108)
int canBuy(const town* currTown, int buildingId)
{
    int cost[NUM_RESOURCES];
    currTown->getBuildCost((type_building_id) buildingId, cost);

    playerData* player = &g_game->m_players[g_netLocalGamePos];
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (player->m_resources[resource] < cost[resource])
            return 0;
    }
    return 1;
}

// E:\gamedcs\castle.cpp:328
VA(0x00461190, 0x91C)
DC_ADDRESS(0x05c278, 0x60c)
MAC_ADDRESS(0x06cb28, 0xa14)  // source-order + sole DoHall caller
void townManager::setupCastle(heroWindow* inCasWin, int isReset)
{
    int i;
    message msg;

    g_castleWindow = inCasWin;
    msg.m_id = MESSAGE_WIDGET;
    msg.m_codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.m_codeY = 0;
    msg.m_extra = g_game->getLocalPlayerGamePos();
    g_castleWindow->broadcastMessage(msg);

    for (i = 0; i < g_numOfTownSpecStrScreen[m_townToView->m_type]; ++i) {
        g_castleBuildOrder[i] = g_townSpecStructScreen[m_townToView->m_type][i];

        if (g_castleBuildOrder[i] >= DWELLING_0_ID) {
            if (m_townToView->hasBuilding(g_castleBuildOrder[i], true))
                g_castleBuildOrder[i] += TOWN_DWELLING_COUNT;
        } else {
            switch (g_castleBuildOrder[i]) {
            case CASTLE_FORT_ID:
                if (m_townToView->hasBuilding(CASTLE_FORT_ID, false)) {
                    g_castleBuildOrder[i] = CASTLE_CITADEL_ID;
                } else if (m_townToView->hasBuilding(CASTLE_CITADEL_ID, true)) {
                    g_castleBuildOrder[i] = CASTLE_CASTLE_ID;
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
                // the bit. TBottomViewTown's and townManager::main's hall
                // chains differ the same way. Byte-flat in all three:
                // hasBuilding with its AND operands swapped, with an implicit
                // bool return, and the table under its original name
                // (?bitNumber@@3PA_JA). DC 370..377 and Mac 0x6ccec..0x6cd6c
                // spell this chain exactly like the mage-guild one below
                // (unbraced arms in DC; byte-flat), which matches. The first
                // optimized-function phase gives 83.38%. See "Which AND
                // operand a hasBuilding chain overwrites" in
                // docs/vc6/regalloc.md.
                if (m_townToView->hasBuilding(HALL_VILLAGE_ID, false)) {
                    g_castleBuildOrder[i] = HALL_TOWN_ID;
                } else if (m_townToView->hasBuilding(HALL_TOWN_ID, false)) {
                    g_castleBuildOrder[i] = HALL_CITY_ID;
                } else if (m_townToView->hasBuilding(HALL_CITY_ID, true)) {
                    g_castleBuildOrder[i] = HALL_CAPITOL_ID;
                }
                break;

            case MAGE_GUILD_ID:
                if (m_townToView->hasBuilding(MAGE_GUILD_ID, false))
                    g_castleBuildOrder[i] = MAGE_GUILD2_ID;
                else if (m_townToView->hasBuilding(MAGE_GUILD2_ID, false))
                    g_castleBuildOrder[i] = MAGE_GUILD3_ID;
                else if (m_townToView->hasBuilding(MAGE_GUILD3_ID, false)) {
                    if (m_townToView->m_type == TOWN_STRONGHOLD
                        || m_townToView->m_type == TOWN_FORTRESS)
                        g_castleBuildOrder[i] = MAGE_GUILD3_ID;
                    else
                        g_castleBuildOrder[i] = MAGE_GUILD4_ID;
                } else if (m_townToView->hasBuilding(MAGE_GUILD4_ID, true)) {
                    // DC lines 398..401 retain this as an if/else pair. VC6
                    // folds that source shape to the retail setne/add sequence;
                    // spelling the arithmetic directly narrows the add to DL.
                    if (m_townToView->m_type == TOWN_CASTLE) {
                        g_castleBuildOrder[i] = MAGE_GUILD4_ID;
                    } else {
                        g_castleBuildOrder[i] = MAGE_GUILD5_ID;
                    }
                }
                break;

            case MARKETPLACE_ID:
                if (m_townToView->hasBuilding(MARKETPLACE_ID, true))
                    g_castleBuildOrder[i] = MARKETPLACE_SILO_ID;
                break;
            }
        }
    }

    switch (m_townToView->m_type) {
    case TOWN_CASTLE:
        if (m_townToView->hasBuilding(DWELLING_2_UPG_ID, true))
            g_castleBuildOrder[14] = HORDE_UPG_ID;
        if (m_townToView->hasBuilding(TAVERN_ID, true))
            g_castleBuildOrder[8] = EXTRA_1_ID;
        if (m_townToView->hasBuilding(DOCK_ID, true))
            g_castleBuildOrder[9] = SPECIAL_BUILDING_ID;
        break;

    case TOWN_RAMPART:
        if (m_townToView->hasBuilding(DWELLING_1_UPG_ID, true))
            g_castleBuildOrder[13] = HORDE_UPG_ID;
        if (m_townToView->hasBuilding(DWELLING_4_UPG_ID, true))
            g_castleBuildOrder[14] = HORDE_2_UPG_ID;
        if (m_townToView->hasBuilding(SPECIAL_BUILDING_ID, false)
            || m_townToView->hasBuilding(EXTRA_0_ID, false)) {
            g_castleBuildOrder[16] = EXTRA_0_ID;
        }
        break;

    case TOWN_TOWER:
        if (m_townToView->hasBuilding(DWELLING_1_UPG_ID, true))
            g_castleBuildOrder[14] = HORDE_UPG_ID;
        break;

    case TOWN_INFERNO:
        if (m_townToView->hasBuilding(DWELLING_0_UPG_ID, true))
            g_castleBuildOrder[13] = HORDE_UPG_ID;
        if (m_townToView->hasBuilding(DWELLING_2_UPG_ID, true))
            g_castleBuildOrder[17] = HORDE_2_UPG_ID;
        break;

    case TOWN_NECROPOLIS:
        if (m_townToView->hasBuilding(DWELLING_0_UPG_ID, true))
            g_castleBuildOrder[14] = HORDE_UPG_ID;
        break;

    case TOWN_DUNGEON:
    case TOWN_STRONGHOLD:
        if (m_townToView->hasBuilding(DWELLING_0_UPG_ID, true))
            g_castleBuildOrder[13] = HORDE_UPG_ID;
        break;

    case TOWN_FORTRESS:
        if (m_townToView->hasBuilding(DWELLING_0_UPG_ID, true))
            g_castleBuildOrder[14] = HORDE_UPG_ID;
        if (m_townToView->hasBuilding(EXTRA_0_ID, false)
            || m_townToView->hasBuilding(EXTRA_1_ID, false)) {
            g_castleBuildOrder[15] = EXTRA_1_ID;
        }
        break;

    case TOWN_CONFLUX:
        if (m_townToView->hasBuilding(DWELLING_0_UPG_ID, true))
            g_castleBuildOrder[14] = HORDE_UPG_ID;
        break;
    }

    m_canBuyMask = 0;
    if (m_townToView->m_builtThisTurn)
        m_canBuildMask = 0;
    else
        m_canBuildMask = m_townToView->getBuildableMask();

    for (i = 0; i < g_numOfTownSpecStrScreen[m_townToView->m_type]; ++i) {
        if (canBuy(m_townToView, g_castleBuildOrder[i]))
            m_canBuyMask |= bitNumber[g_castleBuildOrder[i]];
    }

    msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
    for (i = 0; i < g_numOfTownSpecStrScreen[m_townToView->m_type]; ++i) {
        msg.m_codeY = CASTLE_BUILD_ICON_FIRST_ID + i;
        msg.m_extra = g_castleBuildOrder[i];
        g_castleWindow->broadcastMessage(msg);
    }

    msg.m_codeX = widget::WIDGET_SET_TEXT;
    for (i = 0; i < g_numOfTownSpecStrScreen[m_townToView->m_type]; ++i) {
        msg.m_codeY = CASTLE_BUILD_NAME_FIRST_ID + i;
        msg.m_extraText =
            getBuildingName(m_townToView->m_type, g_castleBuildOrder[i]);
        g_castleWindow->broadcastMessage(msg);
    }

    for (i = 0; i < g_numOfTownSpecStrScreen[m_townToView->m_type]; ++i) {
        int state = -1;
        if (m_townToView->hasBuilding(g_castleBuildOrder[i], true))
            state = 0;
        else if (!(m_canBuildMask & bitNumber[g_castleBuildOrder[i]]))
            state = 1;
        else if (!(m_canBuyMask & bitNumber[g_castleBuildOrder[i]]))
            state = 2;

        if (state != -1) {
            msg.m_codeX = widget::WIDGET_SET_STATUS;
            msg.m_codeY = CASTLE_BUILD_BUTTON_FIRST_ID + i;
            msg.m_extra = widget::WIDGET_DRAWN;
            g_castleWindow->broadcastMessage(msg);
            msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.m_extra = state;
            g_castleWindow->broadcastMessage(msg);
        } else {
            msg.m_codeX = widget::WIDGET_CLEAR_STATUS;
            msg.m_codeY = CASTLE_BUILD_BUTTON_FIRST_ID + i;
            msg.m_extra = widget::WIDGET_DRAWN;
            // Mac retains this clear-status call at 0:0x6d498.
            g_castleWindow->broadcastMessage(msg);
        }
        msg.m_codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.m_codeY = CASTLE_BUILD_FRAME_FIRST_ID + i;
        if (!state)
            msg.m_extra = 0;
        else if (state == -1)
            msg.m_extra = 1;
        else if (m_townToView->canEverBuild(g_castleBuildOrder[i]))
            msg.m_extra = 2;
        else
            msg.m_extra = 3;
        g_castleWindow->broadcastMessage(msg);
    }
}

// E:\gamedcs\castle.cpp:572
// The Dreamcast body carries show_hall_side arms for its two-column hall
// page; Complete shows all eighteen slots at once and has none of them.
// Both building dispatches span -1..43 with the buildings arm first, and
// the click-side help lookup is a fifteen-case switch on the resource-bar
// ids.
VA(0x00461AB0, 0x767)
DC_ADDRESS(0x05c884, 0x77c)
MAC_ADDRESS(0x06d53c, 0x74c)  // THallWindow vtable 0x6437a0 slot 9
int THallWindow::windowHandler(message& msg)
{
    int result = CAdvPopup::windowHandler(msg);
    if (result)
        return result;

    int building = CASTLE_BUILDING_NONE;
    int closeRequested = 0;
    int hover = 0;

    if (msg.m_id == MESSAGE_MOUSE_MOVE || msg.m_id == MESSAGE_WIDGET) {
        if (msg.m_id == MESSAGE_MOUSE_MOVE) {
            g_windowManager->convertToHover(msg);
            hover = 1;
        }

        if (msg.m_codeY >= CASTLE_BUILD_NAME_FIRST_ID
            && msg.m_codeY < CASTLE_BUILD_NAME_FIRST_ID + CASTLE_HALL_SLOT_COUNT) {
            building = msg.m_codeY - CASTLE_BUILD_NAME_FIRST_ID;
        } else if (msg.m_codeY >= CASTLE_BUILD_ICON_FIRST_ID
                   && msg.m_codeY < CASTLE_BUILD_ICON_FIRST_ID + CASTLE_HALL_SLOT_COUNT) {
            building = msg.m_codeY - CASTLE_BUILD_ICON_FIRST_ID;
        } else if (msg.m_codeY >= CASTLE_BUILD_BUTTON_FIRST_ID
                   && msg.m_codeY < CASTLE_BUILD_BUTTON_FIRST_ID + CASTLE_HALL_SLOT_COUNT) {
            building = msg.m_codeY - CASTLE_BUILD_BUTTON_FIRST_ID;
        }
        if (building != CASTLE_BUILDING_NONE)
            building = g_castleBuildOrder[building];

        if (hover) {
            if (g_townManager->m_lastHover == msg.m_codeY)
                return MESSAGE_DISPATCH_CONSUME;
            g_townManager->m_lastHover = msg.m_codeY;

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
                if (g_game->townAlreadyBuiltOn(g_townManager->m_townToView->m_id)) {
                    // Dreamcast castle.cpp:654 names TTextResource::operator[].
                    strcpy(g_text, (*g_generalText)[GENERAL_TEXT_TOWN_ALREADY_BUILT_THIS_TURN]);
                } else if (g_townManager->m_townToView->hasBuilding(building, false)) {
                    sprintf(g_text, g_hallInfo[4],
                            getBuildingName(g_townManager->m_townToView->m_type, building));
                } else if (!(g_townManager->m_canBuildMask & bitNumber[building])) {
                    if (building == HALL_CAPITOL_ID) {
                        if (g_game->m_players[g_townManager->m_townToView->m_owner].hasCapitol()) {
                            strcpy(g_text, g_hallInfo[0]);
                            break;
                        }
                    } else if (building == DOCK_ID) {
                        if (!g_townManager->m_townToView->canBuildDock()) {
                            strcpy(g_text, g_hallInfo[1]);
                            break;
                        }
                    }
                    if (!g_townManager->m_townToView->canEverBuild(building)) {
                        strcpy(g_text, g_hallInfo[2]);
                    } else {
                        sprintf(g_text, g_hallInfo[5],
                                getBuildingName(g_townManager->m_townToView->m_type, building));
                    }
                } else if (!(g_townManager->m_canBuyMask & bitNumber[building])) {
                    sprintf(g_text, g_hallInfo[6],
                            getBuildingName(g_townManager->m_townToView->m_type, building));
                } else {
                    sprintf(g_text, g_hallInfo[7],
                            getBuildingName(g_townManager->m_townToView->m_type, building));
                }
                break;

            case CASTLE_BUILDING_NONE:
                switch (msg.m_codeY) {
                case CASTLE_RESOURCE_TEXT_0_ID:
                case CASTLE_RESOURCE_TEXT_1_ID:
                case CASTLE_RESOURCE_TEXT_2_ID:
                case CASTLE_RESOURCE_TEXT_3_ID:
                case CASTLE_RESOURCE_TEXT_4_ID:
                case CASTLE_RESOURCE_TEXT_5_ID:
                case CASTLE_RESOURCE_TEXT_6_ID:
                case CASTLE_RESOURCE_TEXT_7_ID:
                    strcpy(g_text, g_adventureWindowHelp[
                        g_hallHelpIndices[msg.m_codeY - CASTLE_RESOURCE_TEXT_FIRST_ID]].m_text);
                    break;
                case CASTLE_RESOURCE_BORDER_0_ID:
                case CASTLE_RESOURCE_BORDER_1_ID:
                case CASTLE_RESOURCE_BORDER_2_ID:
                case CASTLE_RESOURCE_BORDER_3_ID:
                case CASTLE_RESOURCE_BORDER_4_ID:
                case CASTLE_RESOURCE_BORDER_5_ID:
                case CASTLE_RESOURCE_BORDER_6_ID:
                    strcpy(g_text, g_adventureWindowHelp[
                        g_hallHelpIndices[msg.m_codeY - CASTLE_RESOURCE_BORDER_FIRST_ID]].m_text);
                    break;
                case DIALOG_RETURN_CLOSE:
                    strcpy(g_text, g_hallInfo[8]);
                    break;
                default:
                    strcpy(g_text, g_hallInfo[9]);
                    break;
                }
                break;
            }

            msg.m_id = MESSAGE_WIDGET;
            msg.m_codeX = widget::WIDGET_SET_TEXT;
            msg.m_codeY = CASTLE_ROLLOVER_TEXT_ID;
            msg.m_extraText = g_text;
            g_townManager->dialogWindow->broadcastMessage(msg);
            g_townManager->dialogWindow->drawWindow(
                false, CASTLE_ROLLOVER_DRAW_FIRST_ID, CASTLE_ROLLOVER_TEXT_ID);
            g_windowManager->updateScreen(8, 0x22c, 0x2de, 0x12);
            return MESSAGE_DISPATCH_CONSUME;
        }
    }

    if (msg.m_id == MESSAGE_WIDGET) {
        switch (msg.m_codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.m_codeY == DIALOG_RETURN_CLOSE) {
                closeRequested = 1;
            }
            break;

        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT: {
            int quickView = (msg.m_qualifier & MESSAGE_MODIFIER_RIGHT) != 0;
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
                for (i = 0; i < g_townManager->m_townObjectCount; ++i) {
                    if (g_townManager->m_townObjects[i]->m_objId == building)
                        break;
                }
                closeRequested = g_townManager->buyBuild(building,
                        g_townManager->m_townToView->hasBuilding(building, true)
                            || !(g_townManager->m_canBuildMask & bitNumber[building])
                            || !(g_townManager->m_canBuyMask & bitNumber[building]),
                        quickView);
                break;
            }

            case CASTLE_BUILDING_NONE:
                switch (msg.m_codeY) {
                case CASTLE_RESOURCE_BORDER_0_ID:
                case CASTLE_RESOURCE_BORDER_1_ID:
                case CASTLE_RESOURCE_BORDER_2_ID:
                case CASTLE_RESOURCE_BORDER_3_ID:
                case CASTLE_RESOURCE_BORDER_4_ID:
                case CASTLE_RESOURCE_BORDER_5_ID:
                case CASTLE_RESOURCE_BORDER_6_ID:
                    strcpy(g_text, g_adventureWindowHelp[
                        g_hallHelpIndices[msg.m_codeY - CASTLE_RESOURCE_BORDER_FIRST_ID]].m_rclick);
                    if (quickView) {
                        normalDialog(g_text, NORMAL_DIALOG_POPUP,
                                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    } else {
                        normalDialog(g_text, NORMAL_DIALOG_DEFAULT,
                                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    }
                    break;
                case CASTLE_RESOURCE_TEXT_0_ID:
                case CASTLE_RESOURCE_TEXT_1_ID:
                case CASTLE_RESOURCE_TEXT_2_ID:
                case CASTLE_RESOURCE_TEXT_3_ID:
                case CASTLE_RESOURCE_TEXT_4_ID:
                case CASTLE_RESOURCE_TEXT_5_ID:
                case CASTLE_RESOURCE_TEXT_6_ID:
                case CASTLE_RESOURCE_TEXT_7_ID:
                    strcpy(g_text, g_adventureWindowHelp[
                        g_hallHelpIndices[msg.m_codeY - CASTLE_RESOURCE_TEXT_FIRST_ID]].m_rclick);
                    if (quickView) {
                        normalDialog(g_text, NORMAL_DIALOG_POPUP,
                                     -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                    } else {
                        normalDialog(g_text, NORMAL_DIALOG_DEFAULT,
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
        msg.m_codeX = msg.m_codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
