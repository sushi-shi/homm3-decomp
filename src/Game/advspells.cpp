#include "era.h"
#include "era_landmarks.h"
#include "era_visits.h"
#include "prefs.h"
#include "includes.h"

#include "advspells.h"
#include "era_magic.h"
#include "era_repairs.h"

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

void advManager::CheckCastSpell()
{
    if (gpGame->GetCurrHeroId() == eHeroNone) {
        Era::refreshRoute();
        return;
    }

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
    // 0x41C5F2. Leaving the adventure spellbook refreshes the route,
    // even on Cancel or when the terrain prevents the cast.
    Era::refreshRoute();
}

// The mastery calculation uses the terrain under the hero. The View
// spells spend mana here. The other spells handle their own costs.
void advManager::CastSpell(SpellID whichSpell)
{
    hero* who = gpGame->GetCurrHero();
    if (who == NULL)
        return;

    const i32 manaBefore = who->mana;
    if (Era::castAdventureSpell(who, whichSpell, true)) {
        // WoG 4:72. CheckCastSpell updates the army and spell points in
        // the bottom view. The mana bar next to the portrait is separate.
        if (who->mana != manaBefore)
            advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
        return;
    }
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
        launch_sample("view.wav");
        ViewWorld(whichSpell, level);
        who->UseSpell(who->GetManaCost(whichSpell));
        break;
    case eSpellDisguise:
        Disguise(level);
        break;
    case eSpellViewAir:
        launch_sample("view.wav");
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
    default:
        // Only adventure spells have map actions.
        break;
    }
}

// Use the first open water tile next to the hero. Move an available
// boat there, or create one with advanced or expert mastery. A failed
// roll still costs mana.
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
    i32 x;
    i32 y;
    for (EMapDirection direction = MAP_DIRECTION_NORTH; direction < MAP_DIRECTION_COUNT;
         direction = EMapDirection(direction + 1)) {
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

void advManager::SkuttleBoat(TSkillMastery level, bool free)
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

    if (!free)
        who->UseSpell(who->GetManaCost(eSpellSkuttleBoat));
}

// The daily limit uses the hero's spell level. Complete charges even for
// a blocked jump. GEM redraws the radar and returns before all three costs.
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
        const bool atSea = (who->flags & hero::HERO_FLAG_IN_BOAT) != 0;
        const bool blocked = atSea != (cell->GroundSet == eTerrainWater);
        if (blocked) {
            if (gpGame->IsLocalHuman(who->playerOwner)) {
                NormalDialog((*GameText)[GENERAL_TEXT_DIMENSION_DOOR_BLOCKED],
                             NORMAL_DIALOG_DEFAULT);
            }
            UpdateRadar(true, true, false, false, false);
        } else {
            TeleportTo(who, destination, traits.m_sample, false, true, false);
        }
        if (!Era::chargeDimensionDoor(blocked))
            return;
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
advManager::GateResult advManager::TownGate(TSkillMastery level, const Era::AdventureVisit* mirror)
{
    const TSpellTraits& traits = akSpellTraits[eSpellPortal];
    const i32 movement_cost[kNumMasteries + 1] = {
        TELEPORT_MOVE_COST, TELEPORT_MOVE_COST,
        TELEPORT_MOVE_COST, EXPERT_TELEPORT_MOVE_COST
    };
    // Only the Mirror visit that opened this window waives the price.
    // A nested spell has its own caller and still pays the normal cost.
    hero* who = gpGame->GetCurrHero();
    NewmapCell* source;
    if (mirror && (!mirror->refresh(who,source) || !who || who->id != gpGame->GetCurrHeroId()))
        return GateUnavailable;
    const i32 day = mirror ? gpGame->get_current_turn() : 0;
    Era::TownChoice chosen = {-1};
    i32 selectedTown = NO_TOWN_ID;

    if (!mirror && who->currMobility < movement_cost[level]) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                         NORMAL_DIALOG_DEFAULT);
        }
        return GateUnavailable;
    }

    i32 numTowns = 0;
    for (u32 i = 0; i < gpGame->townPool.size(); i++) {
        if (gpGame->OnSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner))
            numTowns++;
    }
    if (numTowns == 0) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_TOWN_PORTAL_NO_TOWN],
                         NORMAL_DIALOG_DEFAULT);
        }
        return GateUnavailable;
    }

    if ((who->flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_TOWN_PORTAL_REQUIRES_LAND],
                         NORMAL_DIALOG_DEFAULT);
        }
        return GateUnavailable;
    }

    const bool automatic = mirror && !gpGame->IsHuman(who->playerOwner);
    if (automatic) {
        if (!Era::mirrorDestination(*who, chosen))
            return GateUnavailable;
        selectedTown = chosen.id;
    } else if (level >= eMasteryAdvanced) {
        std::vector<Era::TownChoice> offered;
        TTownGateWindow TGWindow(true);
        for (u32 i = 0; i < gpGame->townPool.size(); i++) {
            if (gpGame->OnSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner)) {
                i32 townId = i;
                if (gpGame->GetTown(townId)->occupyingHero == eHeroNone) {
                    TGWindow.AddTown(townId);
                    if (mirror) {
                        const town& t = gpGame->townPool[i];
                        Era::TownChoice option = {townId,t.mapX,t.mapY,t.mapZ,t.townType,t.playerOwner};
                        offered.push_back(option);
                    }
                }
            }
        }
        TGWindow.DoModal();
        selectedTown = gpWindowManager->dialogReturn;
        if (mirror) {
            for (u32 j = 0; j < offered.size(); ++j)
                if (offered[j].id == selectedTown)
                    chosen = offered[j];
        }
    } else {
        i32 closest_town = NO_TOWN_ID;
        i32 closest_distance_2 = (std::numeric_limits<i32>::max)();
        type_point hero_loc = who->get_location();
        for (u32 i = 0; i < gpGame->townPool.size(); i++) {
            if (gpGame->OnSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner)) {
                i32 townId = i;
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
        return GateCancelled;
    if (mirror && (!mirror->refresh(who,source) || day != gpGame->get_current_turn() ||
        who->id != gpGame->GetCurrHeroId() || (who->flags & hero::HERO_FLAG_IN_BOAT) ||
        !chosen.resolve() || !gpGame->OnSameTeam(who->playerOwner, chosen.owner)))
        return GateUnavailable;

    town* destination = gpGame->GetTown(selectedTown);
    if (destination->occupyingHero != eHeroNone) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog((*GameText)[GENERAL_TEXT_TOWN_PORTAL_TOWN_OCCUPIED],
                         NORMAL_DIALOG_DEFAULT);
        }
        return GateUnavailable;
    }

    // ReMagic charges a person a part of the hero's whole movement.
    i32 move = mirror ? 0 : Era::travelCost(eSpellPortal, who->maxMobility, level, movement_cost[level],
                               gpGame->IsHuman(who->playerOwner));
    const type_point arrival = destination->get_location();
    TeleportTo(who, arrival, traits.m_sample, false, !automatic, false);
    if (mirror) {
        if (!mirror->refresh(who,source,false) || !chosen.resolve())
            return GateUnavailable;
        destination = gpGame->GetTown(selectedTown);
        if (automatic)
            Era::mirrorArrival(*who, selectedTown);
    }
    // "game bug fixes extended.dll" (0x41D9E3): the hero who arrives learns the
    // spells of the guild, without it the one who was there.
    destination->GiveSpells(Era::plugins() ? who : NULL);
    if (mirror && !mirror->refresh(who,source,false))
        return GateUnavailable;
    if (!mirror) {
        who->currMobility -= move;
        who->currMobility = ::max(who->currMobility, 0);
        who->UseSpell(who->GetManaCost(eSpellPortal));
    }
    if (!automatic)
        advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForArtifactTransportWin(
            who, arrival)) {
        CheckEndGame(END_GAME_FORCE_NONE);
    }
    return GateArrived;
}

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
void advManager::Flight(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellFlight];
    hero* who = gpGame->GetCurrHero();
    // ERA lets a hero who flies already cast Fly again for a better
    // effect, for one after learning a higher mastery of Air Magic.
    const bool better = Era::plugins() && who->flightLevel >= eMasteryNone
        && who->flightLevel <= eMasteryExpert && level <= eMasteryExpert
        && traits->m_mastery_bonus[level] > traits->m_mastery_bonus[who->flightLevel];
    if (who->IsFlying(false) && (!better || who->IsWieldingArtifact(eArtifactAngelWings)))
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
void advManager::TeleportTo(hero* who, type_point destination,
                            const char* sample_name,
                            bool bIsRemoteMove,
                            bool draw_changes,
                            bool is_replay)
{
    i32 bOldShowIt = bShowIt;
    if (!draw_changes)
        bShowIt = 0;

    if (!bIsRemoteMove && !is_replay) {
        CMCTeleportHero change(who->id, destination);
        SendMapChange(&change);
        gpGame->record_teleport(who, destination);
    }

    NewmapCell* newCell = GetCell(destination);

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
            // "game bug fixes extended.dll" (0x41DBE8) hides this too with the setting.
            || (!(Era::plugins() && gConfig.BlackoutComputer != 0)
                && MapExtraPosAndAdjacentsSet(destination.x, destination.y,
                                              destination.z,
                                              giCurWatchPlayerBit))) {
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
            i32 fizzleWidth = ADVENTURE_VIEW_WIDTH;
            i32 fizzleHeight = ADVENTURE_VIEW_HEIGHT;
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
