#include "prefs.h"
#include "va.h"
#include "includes.h"

#include "advspells.h"

#include <limits>

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "armygrp.h"
#include "cursor.h"
#include "dimensiondoorwindow.h"
#include "exec.h"
#include "findpath.h"
#include "game.h"
#include "global.h"
#include "kb.h"
#include "misc.h"
#include "mousemgr.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "terrain.h"
#include "towngatewindow.h"
#include "winmgr.h"
#include "netmsg.h"

VA(0x0041c2f0, 0x192)
DC_ADDRESS(0x02194c, 0xe0)
MAC_ADDRESS(0x01cf84, 0x224)
DC_LOC(47, 38)
void advManager::CheckCastSpell()
{
    if (gpGame->GetCurrHeroId() == eHeroNone)
        return;

    MobilizeCurrHero();
    CompleteDraw(false);
    UpdateScreen();
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    hero* currentHero = gpGame->GetCurrHero();
    {
        TSpellbookWindow spell_book_window(*currentHero, NULL,
                                   TSpellbookWindow::eContextAdventure,
                                   currentHero->get_location_special_terrain());
        spell_book_window.DoModal(false);
    }

    if (gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL) {
        TAdventureObjectType objectType = currentHero->get_special_terrain();
        if (objectType == CURSED_GROUND) {
            if (akSpellTraits[gpWindowManager->dialogReturn].m_level
                    > MAX_SPELL_LEVEL_ON_CURSED_GROUND) {
                NormalDialog((*GameText)[GENERAL_TEXT_CURSED_GROUND_HIGH_LEVEL_SPELL],
                             NORMAL_DIALOG_DEFAULT);
            } else {
                CastSpell(SpellID(gpWindowManager->dialogReturn));
            }
        } else if (objectType == GARRISON) {
            NormalDialog((*GameText)[GENERAL_TEXT_ANTI_MAGIC_GARRISON],
                         NORMAL_DIALOG_DEFAULT);
        } else {
            CastSpell(SpellID(gpWindowManager->dialogReturn));
        }

        // Retail bug: after a spell that does not move the hero, the
        // pointer is not worked out again. It stays as it was until the
        // mouse moves. After Scuttle Boat it keeps the spell's pointer
        // until the mouse reaches another tile.
        UpdBottomView(true, true, true);
    }
}

// The mastery calculation uses the terrain under the hero. The View
// spells spend mana here. The other spells handle their own costs.
VA(0x0041c490, 0x404)
DC_ADDRESS(0x021a2c, 0x158)
MAC_ADDRESS(0x01d1a8, 0x1bc)  // linkorder + anchor-callee hero::Fly / get_spell_level
DC_LOC(93, 70)
void advManager::CastSpell(SpellID whichSpell)
{
    hero* who = gpGame->GetCurrHero();
    if (who == NULL)
        return;

    TSkillMastery level;
    TSpecialTerrainType terrain = who->get_location_special_terrain();
    level = who->get_spell_level(whichSpell, terrain);

    switch (whichSpell) {
    case eSpellSummonBoat:
        SummonBoat(level);
        break;
    case eSpellSkuttleBoat:
        SkuttleBoat(level);
        break;
    case eSpellIdentify:
        Identify(level);
        break;
    case eSpellViewEarth:
        launch_sample(DATA_COMPGEN(0x006604C4, castSpellViewSample,
                                   "view.wav"));
        ViewWorld(whichSpell, level);
        who->UseSpell(who->GetManaCost(whichSpell));
        break;
    case eSpellDisguise:
        Disguise(level);
        break;
    case eSpellViewAir:
        launch_sample(DATA_COMPGEN(0x006604C4, castSpellViewSample,
                                   "view.wav"));
        ViewWorld(whichSpell, level);
        who->UseSpell(who->GetManaCost(whichSpell));
        break;
    case eSpellFlight:
        Flight(level);
        break;
    case eSpellWaterWalk:
        WaterWalk(level);
        break;
    case eSpellDimensionWalk:
        DimensionDoor(level);
        break;
    case eSpellPortal:
        TownGate(level);
        break;
    }
}

// Use the first open water tile next to the hero. Move an available
// boat there, or create one with advanced or expert mastery. A failed
// roll still costs mana.
VA(0x0041c8a0, 0x54D)
DC_ADDRESS(0x021b84, 0x4d0)
MAC_ADDRESS(0x01d364, 0x650)  // anchor-callee hero::find_summonable_boat + game::CreateBoat
DC_LOC(171, 149)
void advManager::SummonBoat(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellSummonBoat];

    hero* who = gpGame->GetCurrHero();
    if (who == NULL)
        return;

    type_point point(who->mapX, who->mapY, who->mapZ);
    if (GetCell(point)->GroundSet == eTerrainWater) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            sprintf(gText,
                    (*GameText)[GENERAL_TEXT_SUMMON_BOAT_ALREADY_AT_SEA_FORMAT],
                    who->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    bool foundWater = false;
    NewmapCell* cell;
    int x;
    int y;
    for (int direction = 0; direction < MAP_DIRECTION_COUNT; direction++) {
        x = who->mapX + normalDirTable[direction].m_x;
        y = who->mapY + normalDirTable[direction].m_y;
        if (x >= 0 && x < MAP_WIDTH && y >= 0
            && y < MAP_HEIGHT) {
            cell = GetCell(type_point(x, y, who->mapZ));
            if (cell->type == NOTHING && cell->GroundSet == eTerrainWater) {
                foundWater = true;
                break;
            }
        }
    }
    if (!foundWater) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SUMMON_BOAT_NO_WATER],
                         NORMAL_DIALOG_DEFAULT);
        }
        return;

    }
    if (SRandom(1, 100) <= traits.m_mastery_bonus[level]) {
        boat* theBoat = who->find_summonable_boat();
        if (theBoat != NULL) {
            theBoat->restore_cell();
            // Fade out the old boat only if the player can see the tile.
            if (theBoat->mapZ == map_origin.z
                && theBoat->mapX >= map_origin.x
                && theBoat->mapX < map_origin.x + ADV_TILE_COLUMNS
                && theBoat->mapY >= map_origin.y
                && theBoat->mapY < map_origin.y + ADV_TILE_ROWS) {
                SLimitData boat_limits(
                    ADV_TILE_SIZE * (theBoat->mapX - map_origin.x)
                        - ADV_TILE_SIZE,
                    ADV_TILE_SIZE * (theBoat->mapY - map_origin.y)
                        - ADV_TILE_SIZE,
                    ADV_TILE_SIZE * (theBoat->mapX - map_origin.x)
                        + HERO_BOAT_WIDTH,
                    ADV_TILE_SIZE * (theBoat->mapY - map_origin.y)
                        + HERO_BOAT_HEIGHT);
                boat_limits.Clip(mapLimits);
                gpWindowManager->SaveFizzleSourceX(boat_limits);
                CompleteDraw(false);
                gpWindowManager->FizzleForwardX(boat_limits, USE_DEFAULT_FADE_TIME);
            }
            // Retail bug: moving the boat is neither recorded nor sent. A
            // replay shows it in its new place from the start. Waiting
            // network players see it in the old place until the next saved
            // game arrives.
            theBoat->mapX = x;
            theBoat->mapY = y;
            theBoat->mapZ = who->mapZ;
            theBoat->obscure_cell();
        } else {
            if (level < eMasteryAdvanced
                || gpGame->CreateBoat(x, y, who->mapZ, who->playerOwner,
                                      false, BOAT_TYPE_SUMMONED) < 0) {
                if (gpGame->IsLocalHuman(who->playerOwner)) {
                    NormalDialog((*GameText)[GENERAL_TEXT_SUMMON_BOAT_NONE_AVAILABLE],
                                 NORMAL_DIALOG_DEFAULT);
                }
                return;
            }
        }

        SLimitData boat_limits(
            ADV_TILE_SIZE * (x - map_origin.x) - ADV_TILE_SIZE,
            ADV_TILE_SIZE * (y - map_origin.y) - ADV_TILE_SIZE,
            ADV_TILE_SIZE * (x - map_origin.x) + HERO_BOAT_WIDTH,
            ADV_TILE_SIZE * (y - map_origin.y) + HERO_BOAT_HEIGHT);
        boat_limits.Clip(mapLimits);

        SAMPLE2 sample = LoadPlaySample(traits.m_sample);
        gpWindowManager->SaveFizzleSourceX(boat_limits);
        CompleteDraw(false);
        gpWindowManager->FizzleForwardX(boat_limits, USE_DEFAULT_FADE_TIME);
        UpdateScreen();
        Reseed();
        WaitEndSample(sample);
    } else if (gpGame->IsLocalHuman(who->playerOwner)) {
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_SUMMON_BOAT_FAILED_FORMAT],
                who->name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
    }

    who->UseSpell(who->GetManaCost(eSpellSummonBoat));
}

VA(0x0041cdf0, 0x29D)
DC_ADDRESS(0x022054, 0x206)
MAC_ADDRESS(0x01d9b4, 0x310)  // anchor-vtable TSkuttleBoatWindow ctor/dtor
DC_LOC(328, 61)
void advManager::SkuttleBoat(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellSkuttleBoat];

    {
        TSkuttleBoatWindow skuttle_window;
        skuttle_window.DoModal(false);
    }

    if (gpWindowManager->dialogReturn == MAP_SPELL_TARGET_NONE) {
        NormalDialog((*GameText)[GENERAL_TEXT_SPELL_CANCELLED], NORMAL_DIALOG_DEFAULT);
        return;
    }

    hero* who = gpGame->GetCurrHero();

    if (SRandom(1, 100)
        <= akSpellTraits[eSpellSkuttleBoat].m_mastery_bonus[level]) {
        NewmapCell* cell = GetCell(get_mouse_map_point());
        boat& theBoat = gpGame->boatPool[cell->extraInfo];
        theBoat.restore_cell();

        SLimitData boat_limits(
            ADV_TILE_SIZE * (theBoat.mapX - map_origin.x)
                - ADV_TILE_SIZE,
            ADV_TILE_SIZE * (theBoat.mapY - map_origin.y)
                - ADV_TILE_SIZE,
            ADV_TILE_SIZE * (theBoat.mapX - map_origin.x)
                + HERO_BOAT_WIDTH,
            ADV_TILE_SIZE * (theBoat.mapY - map_origin.y)
                + HERO_BOAT_HEIGHT);
        boat_limits.Clip(mapLimits);

        SAMPLE2 sample = LoadPlaySample(traits.m_sample);
        gpWindowManager->SaveFizzleSourceX(boat_limits);
        CompleteDraw(false);
        gpWindowManager->FizzleForwardX(boat_limits, USE_DEFAULT_FADE_TIME);
        // Retail bug: sinking the boat is neither recorded nor sent. A
        // replay does not show the boat at all. Waiting network players
        // still see it until the next saved game arrives.
        theBoat.allocated = 0;
        Reseed();
        WaitEndSample(sample);
    } else {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            sprintf(gText,
                    (*GameText)[GENERAL_TEXT_SCUTTLE_BOAT_FAILED_FORMAT],
                    who->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
    }

    who->UseSpell(who->GetManaCost(eSpellSkuttleBoat));
}

// The daily limit uses the hero's spell level. A valid selection
// costs movement and mana even when the terrain blocks the jump.
VA(0x0041d090, 0x2C6)
DC_ADDRESS(0x02225c, 0x2b4)
MAC_ADDRESS(0x01dcc4, 0x404)  // anchor-vtable TDimensionDoorWindow ctor/dtor + anchor-callee TeleportTo
DC_LOC(397, 80)
void advManager::DimensionDoor(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellDimensionWalk];
    hero* who = gpGame->GetCurrHero();
    if (who->currMobility <= 0) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                         NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    if (who->dWalkSpellsCast
        >= traits.m_mastery_bonus[who->get_spell_level(eSpellDimensionWalk)]) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            sprintf(gText,
                    (*GameText)[GENERAL_TEXT_DIMENSION_DOOR_LIMIT_FORMAT],
                    who->name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    {
        TDimensionDoorWindow doorWin;
        doorWin.DoModal(false);
    }

    type_point destination = get_mouse_map_point();
    if (destination.is_valid()
        && gpWindowManager->dialogReturn == MAP_SPELL_TARGET_READY) {
        NewmapCell* cell = GetCell(destination);
        if (((who->flags & hero::HERO_FLAG_IN_BOAT) != 0
             && cell->GroundSet != eTerrainWater)
            || ((who->flags & hero::HERO_FLAG_IN_BOAT) == 0
                && cell->GroundSet == eTerrainWater)) {
            if (gpGame->IsLocalHuman(who->playerOwner)) {
                NormalDialog((*GameText)[GENERAL_TEXT_DIMENSION_DOOR_BLOCKED],
                             NORMAL_DIALOG_DEFAULT);
            }
            UpdateRadar(true, true, false, false, false);
        } else {
            TeleportTo(who, destination, traits.m_sample, false, true, false);
        }
        who->currMobility -= level == eMasteryExpert
            ? EXPERT_TELEPORT_MOVE_COST : TELEPORT_MOVE_COST;
        if (who->currMobility < 0)
            who->currMobility = 0;
        who->UseSpell(who->GetManaCost(eSpellDimensionWalk));
        advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
        Reseed();
        ++who->dWalkSpellsCast;
        return;
    }

    UpdateRadar(true, true, false, false, false);
    NormalDialog((*GameText)[GENERAL_TEXT_SPELL_CANCELLED], NORMAL_DIALOG_DEFAULT);
}

// With advanced Town Portal the player chooses an unoccupied allied
// town. At lower levels, choose the nearest allied town in the map
// plane and only then check whether another hero is there.
VA(0x0041d360, 0x5C8)
DC_ADDRESS(0x022510, 0x3d6)
MAC_ADDRESS(0x01e0c8, 0x6c0)  // anchor-vtable TTownGateWindow ctor/dtor
DC_LOC(485, 112)
void advManager::TownGate(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellPortal];
    const int movement_cost[kNumMasteries + 1] = {
        TELEPORT_MOVE_COST, TELEPORT_MOVE_COST,
        TELEPORT_MOVE_COST, EXPERT_TELEPORT_MOVE_COST
    };
    hero* who = gpGame->GetCurrHero();
    int selectedTown = NO_TOWN_ID;

    if (who->currMobility < movement_cost[level]) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                         NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    int numTowns = 0;
    for (unsigned i = 0; i < gpGame->townPool.size(); i++) {
        if (gpGame->OnSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner))
            numTowns++;
    }
    if (numTowns == 0) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_TOWN_PORTAL_NO_TOWN],
                         NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    if ((who->flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_TOWN_PORTAL_REQUIRES_LAND],
                         NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    if (level >= eMasteryAdvanced) {
        TTownGateWindow TGWindow(true);
        for (unsigned i = 0; i < gpGame->townPool.size(); i++) {
            if (gpGame->OnSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner)) {
                int townId = i;
                if (gpGame->GetTown(townId)->occupyingHero == eHeroNone) {
                    TGWindow.AddTown(townId);
                }
            }
        }
        TGWindow.DoModal();
        selectedTown = gpWindowManager->dialogReturn;
    } else {
        int closest_town = NO_TOWN_ID;
        int closest_distance_2 = (std::numeric_limits<int>::max)();
        type_point hero_loc = who->get_location();
        for (unsigned i = 0; i < gpGame->townPool.size(); i++) {
            if (gpGame->OnSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner)) {
                int townId = i;
                type_point town_loc = gpGame->GetTown(townId)->get_location();
                if (hero_loc.DistanceSquared(town_loc)
                    < closest_distance_2) {
                    closest_distance_2
                        = hero_loc.DistanceSquared(town_loc);
                    closest_town = townId;
                }
            }
        }
        selectedTown = closest_town;
    }

    if (selectedTown == NO_TOWN_ID)
        return;

    town* destination = gpGame->GetTown(selectedTown);
    if (destination->occupyingHero != eHeroNone) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_TOWN_PORTAL_TOWN_OCCUPIED],
                         NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    TeleportTo(who, destination->get_location(), traits.m_sample, false, true, false);
    destination->GiveSpells(NULL);
    who->currMobility -= movement_cost[level];
    who->currMobility = ::max(who->currMobility, 0);
    who->UseSpell(who->GetManaCost(eSpellPortal));
    advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForArtifactTransportWin(
            who, destination->get_location())) {
        CheckEndGame(END_GAME_FORCE_NONE);
    }
}

DC_ADDRESS(0x0228e8, 0xdc)
MAC_ADDRESS(0x01e798, 0x138)
DC_LOC(605, 16)
void advManager::Identify(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellIdentify];
    hero* who = gpGame->GetCurrHero();
    SAMPLE2 sample = LoadPlaySample(traits->m_sample);
    who->set_identify_level(level);
    if (gpGame->IsLocalHuman(who->playerOwner)) {
        NormalDialog((*GameText)[GENERAL_TEXT_VISIONS_CAST], NORMAL_DIALOG_DEFAULT);
    }
    who->UseSpell(who->GetManaCost(eSpellIdentify));
    WaitEndSample(sample);
}

// Boots of Levitation make the spell unnecessary on land.
DC_ADDRESS(0x0229c4, 0x7a)
MAC_ADDRESS(0x01e8d0, 0x128)
DC_LOC(629, 17)
void advManager::WaterWalk(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellWaterWalk];
    hero* who = gpGame->GetCurrHero();
    // Retail bug: unlike Fly, the spell can be cast in a boat. It costs the
    // spell points and has no effect there.
    if (who->CanWalkOnWater(false))
        return;

    SAMPLE2 sample = LoadPlaySample(traits->m_sample);
    who->WalkOnWater(level);
    Reseed();
    who->UseSpell(who->GetManaCost(eSpellWaterWalk));
    WaitEndSample(sample);
}

DC_ADDRESS(0x022a40, 0x5a)
MAC_ADDRESS(0x01e9f8, 0xc8)
DC_LOC(654, 12)
void advManager::Disguise(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellDisguise];
    hero* who = gpGame->GetCurrHero();
    SAMPLE2 sample = LoadPlaySample(traits->m_sample);
    who->disguiseLevel = level;
    who->UseSpell(who->GetManaCost(eSpellDisguise));
    WaitEndSample(sample);
}

// Fly charges the hero for the spell.
DC_ADDRESS(0x022a9c, 0xec)
MAC_ADDRESS(0x01eac0, 0x160)
DC_LOC(674, 20)
void advManager::Flight(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellFlight];
    hero* who = gpGame->GetCurrHero();
    if (who->IsFlying(false))
        return;

    if ((who->flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        NormalDialog((*GameText)[GENERAL_TEXT_FLIGHT_BLOCKED_ON_BOAT],
                     NORMAL_DIALOG_DEFAULT);
        return;
    }

    SAMPLE2 sample = LoadPlaySample(traits->m_sample);
    who->Fly(level);
    Reseed();
    WaitEndSample(sample);
}

// A remote move or replay skips transmission and recording. A remote
// move also skips the camera change and fade. The local player hears
// the sound even when drawing is disabled.
//
// Dead in retail (never read; SoD 3.1 /Od 0x44715a, confirmed in Complete):
// GetCell still runs for the old location, but the result goes unused.
VA(0x0041d930, 0x464)
DC_ADDRESS(0x022b88, 0x45c)
MAC_ADDRESS(0x01ec20, 0x4d4)
DC_LOC(703, 127)
void advManager::TeleportTo(hero* who, type_point destination,
                            const char* sample_name,
                            bool bIsRemoteMove,
                            bool draw_changes,
                            bool is_replay)
{
    int bOldShowIt = bShowIt;
    if (!draw_changes)
        bShowIt = 0;

    if (!bIsRemoteMove && !is_replay) {
        SendMapChange(&CMCTeleportHero(who->id, destination));
        gpGame->record_teleport(who, destination);
    }

    NewmapCell* newCell = GetCell(destination);
    NewmapCell* oldCell =
        GetCell(type_point(who->mapX, who->mapY, who->mapZ));

    bool was_mobilized = bCurHeroMobile;
    SetHeroContext(who->id, BETWEEN_HERO_MOVES, false, draw_changes);

    SAMPLE2 teleport_sample;
    teleport_sample.playSample = NULL;
    if (draw_changes || gpCurPlayer->IsLocalHuman()) {
        teleport_sample = LoadPlaySample(sample_name);
        CompleteDraw(false);
    }
    if (draw_changes && !gpCurPlayer->IsLocalHuman()) {
        // Retail bug: the option to hide the computer's moves is only asked
        // for the place of departure. An arrival in sight is always shown.
        if ((gConfig.BlackoutComputer == 0
             && MapExtraPosAndAdjacentsSet(who->mapX, who->mapY, who->mapZ,
                                           giCurWatchPlayerBit))
            || MapExtraPosAndAdjacentsSet(destination.x, destination.y,
                                          destination.z,
                                          giCurWatchPlayerBit)) {
            bShowIt = 1;
        } else {
            bShowIt = 0;
        }
    }
    if (bShowIt)
        HideRoute(1, 1, 1);

    if (!bIsRemoteMove) {
        if (bShowIt || gpCurPlayer->IsLocalHuman()) {
            map_origin.x = destination.x - HERO_VIEW_TILE_X;
            map_origin.y = destination.y - HERO_VIEW_TILE_Y;
            map_origin.z = destination.z;
            advWindow->SetElevationToggleImage(map_origin.z);
        }
    }
    if (bIsRemoteMove)
        who->restore_cell();

    who->mapX = destination.x;
    who->mapY = destination.y;
    who->mapZ = destination.z;
    gpGame->SetVisibility(destination.x, destination.y, destination.z,
                          giCurPlayer, who->GetVisibility(),
                          bIsRemoteMove);

    if ((bShowIt || gpCurPlayer->IsLocalHuman())
        && !bIsRemoteMove) {
        if (bShowIt) {
            int fizzleWidth = ADVENTURE_VIEW_WIDTH;
            int fizzleHeight = ADVENTURE_VIEW_HEIGHT;
            gpWindowManager->SaveFizzleSourceX(
                ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
                fizzleWidth, fizzleHeight);
            gpAdvManager->RedrawAdvScreen(false);
            gpWindowManager->FizzleForwardX(
                ADVENTURE_VIEW_LEFT, ADVENTURE_VIEW_TOP,
                fizzleWidth, fizzleHeight, USE_DEFAULT_FADE_TIME);
            if (teleport_sample.playSample != NULL)
                WaitEndSample(teleport_sample);
        }
    } else {
        cursorVisible = false;
        if (bIsRemoteMove)
            who->obscure_cell();
    }

    if (!was_mobilized)
        DemobilizeCurrHero(false, draw_changes);

    if (bShowIt) {
        SetEnvironmentOrigin(get_map_center(), 1);
    }

    if (newCell->GroundSet != lastTerrain && bShowIt) {
        lastTerrain = newCell->GroundSet;
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
    }

    Reseed();
    if (bShowIt) {
        UpdateRadar(true, true, false, false, false);
        CompleteDraw(false);
        ForceNewHover();
    }

    bShowIt = bOldShowIt;
}
