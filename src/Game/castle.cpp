#include "era_input.h"
#include "text.h"

#include <stdio.h>
#include <string.h>

#include "castle.h"

#include "advmgr.h"
#include "canvas.h"
#include "game.h"
#include "kb.h"
#include "message.h"
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"
#include "widget.h"
#include "winmgr.h"

// One bit per building.
i64 bitNumber[64] = {
    0x0000000000000001LL, 0x0000000000000002LL, 0x0000000000000004LL, 0x0000000000000008LL, 0x0000000000000010LL, 0x0000000000000020LL, 0x0000000000000040LL, 0x0000000000000080LL,
    0x0000000000000100LL, 0x0000000000000200LL, 0x0000000000000400LL, 0x0000000000000800LL, 0x0000000000001000LL, 0x0000000000002000LL, 0x0000000000004000LL, 0x0000000000008000LL,
    0x0000000000010000LL, 0x0000000000020000LL, 0x0000000000040000LL, 0x0000000000080000LL, 0x0000000000100000LL, 0x0000000000200000LL, 0x0000000000400000LL, 0x0000000000800000LL,
    0x0000000001000000LL, 0x0000000002000000LL, 0x0000000004000000LL, 0x0000000008000000LL, 0x0000000010000000LL, 0x0000000020000000LL, 0x0000000040000000LL, 0x0000000080000000LL,
    0x0000000100000000LL, 0x0000000200000000LL, 0x0000000400000000LL, 0x0000000800000000LL, 0x0000001000000000LL, 0x0000002000000000LL, 0x0000004000000000LL, 0x0000008000000000LL,
    0x0000010000000000LL, 0x0000020000000000LL, 0x0000040000000000LL, 0x0000080000000000LL, 0x0000100000000000LL, 0x0000200000000000LL, 0x0000400000000000LL, 0x0000800000000000LL,
    0x0001000000000000LL, 0x0002000000000000LL, 0x0004000000000000LL, 0x0008000000000000LL, 0x0010000000000000LL, 0x0020000000000000LL, 0x0040000000000000LL, 0x0080000000000000LL,
    0x0100000000000000LL, 0x0200000000000000LL, 0x0400000000000000LL, 0x0800000000000000LL, 0x1000000000000000LL, 0x2000000000000000LL, 0x4000000000000000LL, static_cast<i64>(0x8000000000000000ULL)
};
// The hall shows the next upgrade for each building in this order.
u8 castleSlotsBase[kNumTownTypes][CASTLE_HALL_SLOT_COUNT] = {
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
// The number of buildings in each town's row of castleSlotsBase.
const u8 g_hallBuildingCounts[kNumTownTypes] = { 16, 17, 18, 18, 18, 18, 18, 17, 17 };

// Current hall window and the building displayed in each slot.
static heroWindow* casWin;
static u8 castleSlotsUse[CASTLE_HALL_SLOT_COUNT];

// Resource icons and amounts share their help text. Gold comes first
// in the text table and last among the resource widgets.
static const i32 g_hallHelpIndices[NUM_RESOURCES + 1] = {
    TResourceDisplay::HELP_WOOD, TResourceDisplay::HELP_MERCURY,
    TResourceDisplay::HELP_ORE, TResourceDisplay::HELP_SULFUR,
    TResourceDisplay::HELP_CRYSTAL, TResourceDisplay::HELP_GEMS,
    TResourceDisplay::HELP_GOLD, TResourceDisplay::HELP_DAY
};

const char* GetBuildingName(TTownType townType, i32 buildingId)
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

static i32 PlayerCanBuy(i32 playerPos, const town* currTown, i32 buildingId)
{
    i32 cost[NUM_RESOURCES];
    currTown->get_build_cost((type_building_id) buildingId, cost);

    playerData* player = &gpGame->player[playerPos];
    for (i32 resource = 0; resource < NUM_RESOURCES; ++resource) {
        if (player->resources[resource] < cost[resource])
            return 0;
    }
    return 1;
}

i32 CanBuy(const town* currTown, i32 buildingId)
{
    return PlayerCanBuy(giCurPlayer, currTown, buildingId);
}

void townManager::SetupCastle(heroWindow* inCasWin, i32 bIsReset)
{
    const i16 buildingBuilt = 0;
    const i16 buildingUnavailable = 1;
    const i16 buildingUnaffordable = 2;
    i32 i;
    message msg;

    casWin = inCasWin;
    msg.id = MESSAGE_WIDGET;
    msg.codeX = widget::WIDGET_SET_PLAYER_PALETTE_COLORS;
    msg.codeY = 0;
    msg.extra = gpGame->GetLocalPlayerGamePos();
    casWin->BroadcastMessage(msg);

    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        castleSlotsUse[i] = castleSlotsBase[currTown->townType][i];

        if (castleSlotsUse[i] >= DWELLING_0_ID) {
            if (currTown->HasBuilding(castleSlotsUse[i], true))
                castleSlotsUse[i] += kNumCreatureTypesPerTown;
            continue;
        }
        switch (castleSlotsUse[i]) {
        case CASTLE_FORT_ID:
            if (currTown->HasBuilding(CASTLE_FORT_ID, false)) {
                castleSlotsUse[i] = CASTLE_CITADEL_ID;
            } else if (currTown->HasBuilding(CASTLE_CITADEL_ID, true)) {
                castleSlotsUse[i] = CASTLE_CASTLE_ID;
            }
            break;

        case HALL_VILLAGE_ID:
            if (currTown->HasBuilding(HALL_VILLAGE_ID, false)) {
                castleSlotsUse[i] = HALL_TOWN_ID;
            } else if (currTown->HasBuilding(HALL_TOWN_ID, false)) {
                castleSlotsUse[i] = HALL_CITY_ID;
            } else if (currTown->HasBuilding(HALL_CITY_ID, true)) {
                castleSlotsUse[i] = HALL_CAPITOL_ID;
            }
            break;

        case MAGE_GUILD_ID:
            if (currTown->HasBuilding(MAGE_GUILD_ID, false))
                castleSlotsUse[i] = MAGE_GUILD2_ID;
            else if (currTown->HasBuilding(MAGE_GUILD2_ID, false))
                castleSlotsUse[i] = MAGE_GUILD3_ID;
            else if (currTown->HasBuilding(MAGE_GUILD3_ID, false)) {
                if (currTown->townType == eTownStronghold
                    || currTown->townType == eTownFortress)
                    castleSlotsUse[i] = MAGE_GUILD3_ID;
                else
                    castleSlotsUse[i] = MAGE_GUILD4_ID;
            } else if (currTown->HasBuilding(MAGE_GUILD4_ID, true)) {
                if (currTown->townType == eTownCastle) {
                    castleSlotsUse[i] = MAGE_GUILD4_ID;
                } else {
                    castleSlotsUse[i] = MAGE_GUILD5_ID;
                }
            }
            break;

        case MARKETPLACE_ID:
            if (currTown->HasBuilding(MARKETPLACE_ID, true))
                castleSlotsUse[i] = MARKETPLACE_SILO_ID;
            break;
        }
    }

    switch (currTown->townType) {
    case eTownCastle:
        if (currTown->HasBuilding(DWELLING_2_UPG_ID, true))
            castleSlotsUse[14] = HORDE_UPG_ID;
        if (currTown->HasBuilding(TAVERN_ID, true))
            castleSlotsUse[8] = const_brotherhood_of_the_sword;
        if (currTown->HasBuilding(DOCK_ID, true))
            castleSlotsUse[9] = const_lighthouse;
        break;

    case eTownRampart:
        if (currTown->HasBuilding(DWELLING_1_UPG_ID, true))
            castleSlotsUse[13] = HORDE_UPG_ID;
        if (currTown->HasBuilding(DWELLING_4_UPG_ID, true))
            castleSlotsUse[14] = HORDE_2_UPG_ID;
        if (currTown->HasBuilding(const_mystic_garden, false)
            || currTown->HasBuilding(const_rainbow, false)) {
            castleSlotsUse[16] = const_rainbow;
        }
        break;

    case eTownTower:
        if (currTown->HasBuilding(DWELLING_1_UPG_ID, true))
            castleSlotsUse[14] = HORDE_UPG_ID;
        break;

    case eTownInferno:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            castleSlotsUse[13] = HORDE_UPG_ID;
        if (currTown->HasBuilding(DWELLING_2_UPG_ID, true))
            castleSlotsUse[17] = HORDE_2_UPG_ID;
        break;

    case eTownNecropolis:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            castleSlotsUse[14] = HORDE_UPG_ID;
        break;

    case eTownDungeon:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            castleSlotsUse[13] = HORDE_UPG_ID;
        break;

    case eTownStronghold:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            castleSlotsUse[13] = HORDE_UPG_ID;
        break;

    case eTownFortress:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            castleSlotsUse[14] = HORDE_UPG_ID;
        if (currTown->HasBuilding(const_blood_obelisk, false)
            || currTown->HasBuilding(const_glyphs_of_fear, false)) {
            castleSlotsUse[15] = const_glyphs_of_fear;
        }
        break;

    case eTownConflux:
        if (currTown->HasBuilding(DWELLING_0_UPG_ID, true))
            castleSlotsUse[14] = HORDE_UPG_ID;
        break;
    }

    canBuyMask = 0;
    if (currTown->builtThisTurn)
        canBuildMask = 0;
    else
        canBuildMask = currTown->get_buildable_mask();

    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        if (PlayerCanBuy(InformedPlayer(), currTown, castleSlotsUse[i]))
            canBuyMask |= bitNumber[castleSlotsUse[i]];
    }

    msg.codeX = widget::WIDGET_SET_ICON_FRAME;
    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        msg.codeY = CASTLE_BUILD_ICON_FIRST_ID + i;
        msg.extra = castleSlotsUse[i];
        casWin->BroadcastMessage(msg);
    }

    msg.codeX = widget::WIDGET_SET_TEXT;
    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        msg.codeY = CASTLE_BUILD_NAME_FIRST_ID + i;
        msg.extra =
            reinterpret_cast<intptr_t>(GetBuildingName(currTown->GetTownType(), castleSlotsUse[i]));
        casWin->BroadcastMessage(msg);
    }

    for (i = 0; i < g_hallBuildingCounts[currTown->townType]; ++i) {
        i32 state = -1;
        if (currTown->HasBuilding(castleSlotsUse[i], true))
            state = buildingBuilt;
        else if (!(canBuildMask & bitNumber[castleSlotsUse[i]]))
            state = buildingUnavailable;
        else if (!(canBuyMask & bitNumber[castleSlotsUse[i]]))
            state = buildingUnaffordable;

        if (state != -1) {
            msg.codeX = widget::WIDGET_SET_STATUS;
            msg.codeY = CASTLE_BUILD_BUTTON_FIRST_ID + i;
            msg.extra = widget::WIDGET_DRAWN;
            casWin->BroadcastMessage(msg);
            msg.codeX = widget::WIDGET_SET_ICON_FRAME;
            msg.extra = state;
            casWin->BroadcastMessage(msg);
        } else {
            msg.codeX = widget::WIDGET_CLEAR_STATUS;
            msg.extra = widget::WIDGET_DRAWN;
            msg.codeY = CASTLE_BUILD_BUTTON_FIRST_ID + i;
            casWin->BroadcastMessage(msg);
        }
        msg.codeX = widget::WIDGET_SET_ICON_FRAME;
        msg.codeY = CASTLE_BUILD_FRAME_FIRST_ID + i;
        if (!state)
            msg.extra = 0;
        else if (state == -1)
            msg.extra = 1;
        else if (currTown->can_ever_build((type_building_id) castleSlotsUse[i]))
            msg.extra = 2;
        else
            msg.extra = 3;
        casWin->BroadcastMessage(msg);
    }
}

// The Windows hall fits all eighteen building slots on one page.
i32 THallWindow::WindowHandler(message& msg)
{
    if (Era::screenInput(Era::HallScreen, msg))
        return MESSAGE_DISPATCH_CONSUME;
    i32 result = CAdvPopup::WindowHandler(msg);
    if (result)
        return result;

    i32 i;
    i32 building = CASTLE_BUILDING_NONE;
    i32 closeRequested = 0;
    i32 quickView;
    i32 hover = 0;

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
            building = castleSlotsUse[building];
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
                        GetBuildingName(gpTownManager->currTown->GetTownType(), building));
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
                            GetBuildingName(gpTownManager->currTown->GetTownType(), building));
            } else if (!(gpTownManager->canBuyMask & bitNumber[building])) {
                sprintf(gText, cHallInfo[6],
                        GetBuildingName(gpTownManager->currTown->GetTownType(), building));
            } else {
                sprintf(gText, cHallInfo[7],
                        GetBuildingName(gpTownManager->currTown->GetTownType(), building));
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
        msg.codeY = CASTLE_ROLLOVER_TEXT_ID;
        msg.extra = reinterpret_cast<intptr_t>(gText);
        gpTownManager->dialogWindow->BroadcastMessage(msg);
        gpTownManager->dialogWindow->DrawWindow(
            false, CASTLE_ROLLOVER_DRAW_FIRST_ID,
            CASTLE_ROLLOVER_TEXT_ID);
        gpWindowManager->UpdateScreen(
            x + 8, y + (m_framedArt ? FRAMED_SCREEN_STATUS_Y : 556), 734,
            STATUS_BAR_HEIGHT);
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
                // Unused.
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
