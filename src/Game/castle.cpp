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

// The frame, name, icon and button for each position share a slot number.
enum ECastleHallWidgetId {
    CASTLE_BUILDING_NONE = -1,
    CASTLE_BUILD_FRAME_FIRST_ID = 0x190,
    CASTLE_BUILD_NAME_FIRST_ID = 0x258,
    CASTLE_BUILD_ICON_FIRST_ID = 0x2bc,
    CASTLE_BUILD_BUTTON_FIRST_ID = 0x320,
    CASTLE_ROLLOVER_DRAW_FIRST_ID = 0x1f5
};

// One bit per building.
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
// The hall shows the next upgrade for each building in this order.
DATA(0x0066cf98) unsigned char g_hallBuildingIds[kNumTownTypes][CASTLE_HALL_SLOT_COUNT] = {
    { // Castle
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, DOCK_ID,
        MARKETPLACE_ID, CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID,
        const_horse_stable
    },
    { // Rampart
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, MARKETPLACE_ID,
        CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID, HORDE_2_ID,
        const_treasury, const_mystic_garden
    },
    { // Tower
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, const_library,
        MARKETPLACE_ID, CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID,
        const_watchtower, const_wall_of_glyphic_knowledge, ARTIFACT_MERCHANTS_ID
    },
    { // Inferno
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, MARKETPLACE_ID,
        CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID, const_brimstone_stormclouds,
        const_castle_gate, const_order_of_pain, HORDE_2_ID
    },
    { // Necropolis
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, DOCK_ID,
        MARKETPLACE_ID, CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID,
        const_necromancy_amplifier, const_skeleton_transformer, const_shroud_generator
    },
    { // Dungeon
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, MARKETPLACE_ID,
        CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID,
        ARTIFACT_MERCHANTS_ID, const_mana_vortex, const_portal_of_summoning,
        const_academy_of_battle_scholars
    },
    { // Stronghold
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, MARKETPLACE_ID,
        CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID, const_freelancers_guild,
        const_ballista_works, const_hall_of_valhalla, const_escape_tunnel
    },
    { // Fortress
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, DOCK_ID,
        MARKETPLACE_ID, CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID,
        const_blood_obelisk, const_defense_cage
    },
    { // Conflux
        DWELLING_0_ID, DWELLING_1_ID, DWELLING_2_ID, DWELLING_3_ID, DWELLING_4_ID,
        DWELLING_5_ID, DWELLING_6_ID, MAGE_GUILD_ID, TAVERN_ID, DOCK_ID,
        MARKETPLACE_ID, CASTLE_FORT_ID, HALL_VILLAGE_ID, BLACKSMITH_ID, HORDE_ID,
        ARTIFACT_MERCHANTS_ID, MAGIC_UNIVERSITY_ID
    },
};
// The number of buildings in each town's row of g_hallBuildingIds.
DATA(0x0066d03c) unsigned char g_hallBuildingCounts[kNumTownTypes] = { 16, 17, 18, 18, 18, 18, 18, 17, 17 };

// Current hall window and the building displayed in each slot.
DATA(0x00694e60)
static heroWindow* g_buildMenuWindow;
DATA(0x00694e70)
static unsigned char g_hallMenuSlots[CASTLE_HALL_SLOT_COUNT];

// Resource icons and amounts share their help text. Gold comes first
// in the text table and last among the resource widgets.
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
            return gSpecialBuildingNames[townType][SILO_TEXT_ROW];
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

// Evidence: SoD 3.1 /Od 0x4b0490 has separate Dungeon and Stronghold
// cases. Combining them changes the buildable mask test.
VA(0x00461190, 0x91C)
DC_ADDRESS(0x05c278, 0x60c)
MAC_ADDRESS(0x06cb28, 0xa14)
DC_LOC(328, 241)
void townManager::SetupCastle(heroWindow* inCasWin, int bIsReset)
{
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
                g_hallMenuSlots[i] += kNumCreatureTypesPerTown;
            continue;
        }
        switch (g_hallMenuSlots[i]) {
        case CASTLE_FORT_ID:
            if (currTown->HasBuilding(CASTLE_FORT_ID, false)) {
                g_hallMenuSlots[i] = CASTLE_CITADEL_ID;
            } else if (currTown->HasBuilding(CASTLE_CITADEL_ID, true)) {
                g_hallMenuSlots[i] = CASTLE_CASTLE_ID;
            }
            break;

        case HALL_VILLAGE_ID:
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

    switch (currTown->townType) {
    case eTownCastle:
        if (currTown->HasBuilding(DWELLING_2_UPG_ID, true))
            g_hallMenuSlots[14] = HORDE_UPG_ID;
        if (currTown->HasBuilding(TAVERN_ID, true))
            g_hallMenuSlots[8] = const_brotherhood_of_the_sword;
        if (currTown->HasBuilding(DOCK_ID, true))
            g_hallMenuSlots[9] = const_lighthouse;
        break;

    case eTownRampart:
        if (currTown->HasBuilding(DWELLING_1_UPG_ID, true))
            g_hallMenuSlots[13] = HORDE_UPG_ID;
        if (currTown->HasBuilding(DWELLING_4_UPG_ID, true))
            g_hallMenuSlots[14] = HORDE_2_UPG_ID;
        if (currTown->HasBuilding(const_mystic_garden, false)
            || currTown->HasBuilding(const_rainbow, false)) {
            g_hallMenuSlots[16] = const_rainbow;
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
        if (currTown->HasBuilding(const_blood_obelisk, false)
            || currTown->HasBuilding(const_glyphs_of_fear, false)) {
            g_hallMenuSlots[15] = const_glyphs_of_fear;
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
            g_buildMenuWindow->BroadcastMessage(msg);
        }
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = CASTLE_BUILD_FRAME_FIRST_ID + i;
        if (!state)
            msg.extra = 0;
        else if (state == -1)
            msg.extra = 1;
        else if (currTown->can_ever_build((type_building_id) g_hallMenuSlots[i]))
            msg.extra = 2;
        else
            msg.extra = 3;
        g_buildMenuWindow->BroadcastMessage(msg);
    }
}

// The Windows hall fits all eighteen building slots on one page.
VA(0x00461AB0, 0x767)
DC_ADDRESS(0x05c884, 0x77c)
MAC_ADDRESS(0x06d53c, 0x74c)
DC_LOC(572, 309)
int THallWindow::WindowHandler(message& msg)
{
    int result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    const short ROLLOVER_TEXT_ID = 0x1f6;
    int i;
    int building = CASTLE_BUILDING_NONE;
    int closeRequested = 0;
    int quickView;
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
    }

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
                strcpy(gText, (*GameText)[GENERAL_TEXT_TOWN_ALREADY_BUILT_THIS_TURN]);
            } else if (gpTownManager->currTown->HasBuilding(building, false)) {
                sprintf(gText, cHallInfo[4],
                        GetBuildingName(gpTownManager->currTown->townType, building));
            } else if (!(gpTownManager->canBuildMask & bitNumber[building])) {
                if (building == HALL_CAPITOL_ID
                    && gpGame->player[gpTownManager->currTown->playerOwner].HasCapitol())
                    strcpy(gText, cHallInfo[0]);
                else if (building == DOCK_ID
                         && !gpTownManager->currTown->CanBuildDock())
                    strcpy(gText, cHallInfo[1]);
                else if (!gpTownManager->currTown->can_ever_build((type_building_id) building))
                    strcpy(gText, cHallInfo[2]);
                else
                    sprintf(gText, cHallInfo[5],
                            GetBuildingName(gpTownManager->currTown->townType, building));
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
        msg.codeY = ROLLOVER_TEXT_ID;
        msg.extra = reinterpret_cast<int>(gText);
        gpTownManager->dialogWindow->BroadcastMessage(msg);
        gpTownManager->dialogWindow->DrawWindow(
            false, CASTLE_ROLLOVER_DRAW_FIRST_ID, ROLLOVER_TEXT_ID);
        gpWindowManager->UpdateScreen(8, 556, 734, 18);
        return MESSAGE_DISPATCH_CONSUME;
    }

    if (msg.id == MESSAGE_WIDGET) {
        switch (msg.codeX) {
        case widget::WIDGET_DESELECT:
            if (msg.codeY == DIALOG_RETURN_CLOSE) {
                closeRequested = 1;
            }
            break;

        case widget::WIDGET_SELECT:
        case widget::WIDGET_RIGHT_SELECT:
            quickView = (msg.qualifier & MESSAGE_MODIFIER_RIGHT) != 0;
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
                // Dead in retail (never used; SoD 3.1 /Od 0x4b1535, confirmed in Complete):
                // BuyBuild takes the building ID and ignores this search result.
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
                        NormalDialog(gText, NORMAL_DIALOG_POPUP);
                    } else {
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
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
                        NormalDialog(gText, NORMAL_DIALOG_POPUP);
                    } else {
                        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
                    }
                    break;
                }
                break;
            }
            break;
        }
    }

    if (closeRequested) {
        msg.codeX = msg.codeY = widget::WIDGET_END_DIALOG;
        return MESSAGE_DISPATCH_FORWARD;
    }
    return MESSAGE_DISPATCH_CONSUME;
}
