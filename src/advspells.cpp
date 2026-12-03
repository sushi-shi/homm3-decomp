#include "prefs.h"
#include "va.h"
#include "includes.h"

#include <limits>

#include "advspells.h"

#include "advmgr.h"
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

VA(0x0041c2f0, 0x192)
DC_ADDRESS(0x02194c, 0xe0)
MAC_ADDRESS(0x01cf84, 0x224)
void advManager::CheckCastSpell()
{
    if (gpGame->getCurrHeroId() == -1)
        return;

    MobilizeCurrHero(0, false, true);
    CompleteDraw(false);
    UpdateScreen(0, 0);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    hero* currentHero = gpGame->getCurrHero();
    {
        TSpellbookWindow spellBookWindow(*currentHero, NULL,
                                   TSpellbookWindow::eContextAdventure,
                                   currentHero->get_special_terrain());
        spellBookWindow.doModal(false);
    }

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_CANCEL)
        return;

    TAdventureObjectType objectType = currentHero->getSpecialTerrainObjectType();
    if (objectType == CURSED_GROUND) {
        if (akSpellTraits[gpWindowManager->dialogReturn].m_level > 1) {
            NormalDialog(
                g_generalText->GetText(GENERAL_TEXT_CURSED_GROUND_HIGH_LEVEL_SPELL),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            CastSpell(gpWindowManager->dialogReturn);
        }
    } else if (objectType == GARRISON) {
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_GARRISON_ADVENTURE_SPELL),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        CastSpell(gpWindowManager->dialogReturn);
    }

    UpdBottomView(1, 1, 1);
}

// E:\gamedcs\advspells.cpp:93
// The dispatcher, and the ONE place every adventure spell is charged from.
// Ten ascending cases; four of the arms are Dreamcast handlers inlined here
// because each has exactly this one call site. Each arm re-derives its own
// `who` because each inlined handler opens with its own
// game::GetCurrHero, and the two ViewWorld arms hand their own case value
// to both ViewWorld and GetManaCost.
VA(0x0041c490, 0x404)
DC_ADDRESS(0x021a2c, 0x158)
MAC_ADDRESS(0x01d1a8, 0x1bc)  // linkorder + anchor-callee hero::Fly / get_spell_level
void advManager::CastSpell(SpellID whichSpell)
{
    hero* who = gpGame->getCurrHero();
    if (who == NULL)
        return;

    TSkillMastery level = who->get_spell_level(whichSpell);

    switch (whichSpell) {
    case eSpellSummonBoat:
        SummonBoat(level);
        break;
    case eSpellScuttleBoat:
        SkuttleBoat(level);
        break;
    case eSpellVisions:
        Identify(level);
        break;
    case eSpellViewEarth:
        launch_sample(DATA_COMPGEN(0x006604C4, castSpellViewSample,
                                   "view.wav"),
                      -1, 3);
        ViewWorld(eSpellViewEarth, level);
        who->UseSpell(who->GetManaCost(eSpellViewEarth));
        break;
    case eSpellDisguise:
        Disguise(level);
        break;
    case eSpellViewAir:
        launch_sample(DATA_COMPGEN(0x006604C4, castSpellViewSample,
                                   "view.wav"),
                      -1, 3);
        ViewWorld(eSpellViewAir, level);
        who->UseSpell(who->GetManaCost(eSpellViewAir));
        break;
    case eSpellFly:
        Flight(level);
        break;
    case eSpellWaterWalk:
        WaterWalk(level);
        break;
    case eSpellDimensionDoor:
        DimensionDoor(level);
        break;
    case eSpellTownPortal:
        TownGate(level);
        break;
    }
}

// E:\gamedcs\advspells.cpp:171
// Summon Boat. The caster must be ashore; the spell then looks for the
// first free water tile in the eight-neighbour order findpath's
// normalDirTable fixes, rolls against the mastery row, and either MOVES the
// hero's own summonable boat there (fizzling it out of its old square first,
// but only while that square is on the displayed 19x17 radar window) or, at
// advanced mastery and above, builds a new one.

// The old-position visibility test is what the two SLimitData clips are
// for: the boat's previous cell stays out of the fizzle when it is off the
// current view.

// The foundWater flag records the actual successful cell test while
// preserving search order and refusal side effects.
VA(0x0041c8a0, 0x54D)
DC_ADDRESS(0x021b84, 0x4d0)
MAC_ADDRESS(0x01d364, 0x650)  // anchor-callee hero::find_summonable_boat + game::CreateBoat
void advManager::SummonBoat(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellSummonBoat];

    hero* who = gpGame->getCurrHero();
    if (who == NULL)
        return;

    type_point point = who->get_location();
    if (GetCell(point)->GroundSet == eTerrainWater) {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            sprintf(gText,
                    (*g_generalText)[GENERAL_TEXT_SUMMON_BOAT_ALREADY_AT_SEA_FORMAT],
                    who->name);
            NormalDialog(gText,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    int x;
    int y;
    int direction;
    bool foundWater = false;
    for (direction = 0; direction < MAP_DIRECTION_COUNT; direction++) {
        x = who->mapX + normalDirTable[direction].m_x;
        y = who->mapY + normalDirTable[direction].m_y;
        if (x >= 0 && x < MAP_WIDTH && y >= 0
            && y < MAP_HEIGHT) {
            NewmapCell* cell = GetCell(type_point(x, y, who->mapZ));
            if (cell->m_typeValue == 0 && cell->GroundSet == eTerrainWater) {
                foundWater = true;
                break;
            }
        }
    }
    if (!foundWater) {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*g_generalText)[GENERAL_TEXT_SUMMON_BOAT_NO_WATER],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;

    }
    if (SRandom(1, 100) <= traits.m_mastery_bonus[level]) {
        boat* theBoat = who->find_summonable_boat();
        if (theBoat != NULL) {
            theBoat->restore_cell();
            // Only fizzle the boat's OLD square while it is on the radar
            // window - 19 cells across and 17 down from radarOrigin.
            if (theBoat->mapZ == map_origin.z
                && theBoat->mapX >= map_origin.x
                && theBoat->mapX < map_origin.x + 19
                && theBoat->mapY >= map_origin.y
                && theBoat->mapY < map_origin.y + 17) {
                SLimitData boatLimits(32 * (theBoat->mapX - map_origin.x) - 32, 32 * (theBoat->mapY - map_origin.y) - 32,
                                      32 * ((theBoat->mapX - map_origin.x) + 3), 32 * ((theBoat->mapY - map_origin.y) + 2));
                boatLimits.Clip(g_advMapViewLimits);
                gpWindowManager->SaveFizzleSourceX(boatLimits);
                CompleteDraw(false);
                gpWindowManager->FizzleForwardX(boatLimits, -1);
            }
            theBoat->mapX = x;
            theBoat->mapY = y;
            theBoat->mapZ = who->mapZ;
            theBoat->obscure_cell();
        } else {
            if (level < eMasteryAdvanced
                || gpGame->createBoat(x, y, who->mapZ, who->playerOwner, false, 0)
                       < 0) {
                if (gpGame->isLocalHuman(who->playerOwner)) {
                    NormalDialog(
                        (*g_generalText)[GENERAL_TEXT_SUMMON_BOAT_NONE_AVAILABLE],
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                }
                return;
            }
        }

        SLimitData boatLimits(((x - map_origin.x) - 1) * 32, ((y - map_origin.y) - 1) * 32,
                              ((x - map_origin.x) + 3) * 32, ((y - map_origin.y) + 2) * 32);
        boatLimits.Clip(g_advMapViewLimits);

        SAMPLE2 sample = LoadPlaySample(traits.m_sample);
        gpWindowManager->SaveFizzleSourceX(boatLimits);
        CompleteDraw(false);
        gpWindowManager->FizzleForwardX(boatLimits, -1);
        UpdateScreen(0, 0);
        Reseed(0, 0);
        WaitEndSample(sample, -1);
    } else if (gpGame->isLocalHuman(who->playerOwner)) {
        sprintf(gText,
                (*g_generalText)[GENERAL_TEXT_SUMMON_BOAT_FAILED_FORMAT],
                who->name);
        NormalDialog(gText,
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    who->UseSpell(who->GetManaCost(eSpellSummonBoat));
}

// E:\gamedcs\advspells.cpp:328
VA(0x0041cdf0, 0x29D)
DC_ADDRESS(0x022054, 0x206)
MAC_ADDRESS(0x01d9b4, 0x310)  // anchor-vtable TSkuttleBoatWindow ctor/dtor
void advManager::SkuttleBoat(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellScuttleBoat];

    {
        TSkuttleBoatWindow skuttleWindow;
        skuttleWindow.doModal(false);
    }

    if (gpWindowManager->dialogReturn == 0) {
        NormalDialog(
            g_generalText->GetText(GENERAL_TEXT_ADVENTURE_SPELL_NO_TARGET),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    hero* who = gpGame->getCurrHero();

    if (SRandom(1, 100)
        <= akSpellTraits[eSpellScuttleBoat].m_mastery_bonus[level]) {
        // The CONST get_map_center overload
        // (?get_map_center@advManager@@QBE...).
        boat& theBoat = *gpGame->getBoat(
            GetCell(get_mouse_map_point())
                ->m_extraInfo);
        theBoat.restore_cell();

        // The fizzle covers the boat's sprite footprint: one cell of slack
        // left and above, three cells wide and two deep, in 32-pixel map
        // cells relative to the current radar origin.
        SLimitData boatLimits(
            32 * (theBoat.mapX - map_origin.x) - 32,
            32 * (theBoat.mapY - map_origin.y) - 32,
            32 * (theBoat.mapX - map_origin.x + 3),
            32 * (theBoat.mapY - map_origin.y + 2));
        boatLimits.Clip(g_advMapViewLimits);

        SAMPLE2 sample = LoadPlaySample(traits.m_sample);
        gpWindowManager->SaveFizzleSourceX(boatLimits);
        CompleteDraw(false);
        gpWindowManager->FizzleForwardX(boatLimits, -1);
        theBoat.allocated = 0;
        Reseed(0, 0);
        WaitEndSample(sample, -1);
    } else {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            sprintf(gText,
                    (*g_generalText)[GENERAL_TEXT_SCUTTLE_BOAT_FAILED_FORMAT],
                    who->name);
            NormalDialog(gText,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
    }

    who->UseSpell(who->GetManaCost(eSpellScuttleBoat));
}

// E:\gamedcs\advspells.cpp:397
// The handler order SkuttleBoat / DimensionDoor / TownGate follows the
// Dreamcast's own advspells.cpp line order. The four small DC handlers
// between TownGate and TeleportTo (Identify, WaterWalk, Disguise, Flight)
// are inlined into CastSpell; hero::Fly is Flight's own body.
// DC398 names GetCurrHero, DC414 the one-argument get_spell_level,
// DC425..427 the scoped doorWin, and DC462 one-argument GetManaCost.
// The traits reference and mastery parameter retain their recorded types.
VA(0x0041d090, 0x2C6)
DC_ADDRESS(0x02225c, 0x2b4)
MAC_ADDRESS(0x01dcc4, 0x404)  // anchor-vtable TDimensionDoorWindow ctor/dtor + anchor-callee TeleportTo
void advManager::DimensionDoor(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellDimensionDoor];
    hero* who = gpGame->getCurrHero();
    if (who->currMobility <= 0) {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*g_generalText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    TSkillMastery mastery = who->get_spell_level(eSpellDimensionDoor);
    if (who->dWalkSpellsCast >= traits.m_mastery_bonus[mastery]) {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            sprintf(gText,
                    (*g_generalText)[GENERAL_TEXT_DIMENSION_DOOR_LIMIT_FORMAT],
                    who->name);
            NormalDialog(gText,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    {
        TDimensionDoorWindow doorWin;
        doorWin.doModal(false);
    }

    type_point destination = get_mouse_map_point();
    if (destination.is_valid() && gpWindowManager->dialogReturn == 1) {
        NewmapCell* cell = GetCell(destination);
        if (((who->flags & hero::HERO_FLAG_IN_BOAT) != 0
             && cell->GroundSet != eTerrainWater)
            || ((who->flags & hero::HERO_FLAG_IN_BOAT) == 0
                && cell->GroundSet == eTerrainWater)) {
            if (gpGame->isLocalHuman(who->playerOwner)) {
                NormalDialog(
                    (*g_generalText)[GENERAL_TEXT_DIMENSION_DOOR_BLOCKED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            }
            UpdateRadar(true, true, false, false, false);
        } else {
            TeleportTo(who, destination, traits.m_sample, false, true, false);
        }
        who->currMobility -= level == eMasteryExpert ? 200 : 300;
        if (who->currMobility < 0)
            who->currMobility = 0;
        who->UseSpell(who->GetManaCost(eSpellDimensionDoor));
        advWindow->UpdateHeroLocator(-1, true, true);
        Reseed(0, 0);
        ++who->dWalkSpellsCast;
        return;
    }

    UpdateRadar(true, true, false, false, false);
    NormalDialog(
        g_generalText->GetText(GENERAL_TEXT_ADVENTURE_SPELL_NO_TARGET),
        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

// E:\gamedcs\advspells.cpp:485
// Town Portal. Three refusals up front (no movement, no team town, cast
// from a boat), then the destination: at advanced/expert mastery a
// TTownGateWindow lists every eligible town, at novice/basic the caster is
// sent to the NEAREST one, chosen by squared map distance with no z term.

// The two loops that pick a town both spell the team test as
// game::OnSameTeam, and both reach the record through game::GetTown.
//
// The AddTown call is TTownGateWindow::AddTown, a member call with one
// argument that pushes onto TTownGateWindow::Towns.

// DC records const movement_cost[4], const traits by reference, GetCurrHero,
// and one-argument GetManaCost. DistanceSquared keeps its const-reference
// interface (struct.h:120) with X-before-Y locals; both callers pass the
// local town location directly. The max facade and text[] keep their
// proven boundaries. DC549 initializes nearest distance before DC552
// heroLocation; DC564 stores closest_distance_2 before DC565 stores
// closest_town. DC 561 tests DistanceSquared and DC 564 calls it again with
// no local between them.
// Original local names: TGWindow, closest_town, closest_distance_2,
// hero_loc, town_loc; normalized below without changing their scopes.
VA(0x0041d360, 0x5C8)
DC_ADDRESS(0x022510, 0x3d6)
MAC_ADDRESS(0x01e0c8, 0x6c0)  // anchor-vtable TTownGateWindow ctor/dtor
void advManager::TownGate(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellTownPortal];
    const int movementCost[4] = {300, 300, 300, 200};
    hero* who = gpGame->getCurrHero();

    int cost = movementCost[level];
    if (who->currMobility < cost) {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*g_generalText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    int numTowns = 0;
    for (unsigned i = 0; i < gpGame->townPool.size(); i++) {
        if (gpGame->onSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner))
            numTowns++;
    }
    if (numTowns == 0) {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*g_generalText)[GENERAL_TEXT_TOWN_PORTAL_NO_TOWN],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if ((who->flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*g_generalText)[GENERAL_TEXT_SPELL_NOT_FROM_BOAT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    int selectedTown;
    if (level >= eMasteryAdvanced) {
        TTownGateWindow tgWindow(true);
        for (unsigned i = 0; i < gpGame->townPool.size(); i++) {
            if (gpGame->onSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner)) {
                if (gpGame->getTown(i)->occupyingHero == -1) {
                    tgWindow.AddTown(i);
                }
            }
        }
        tgWindow.DoModal();
        selectedTown = gpWindowManager->dialogReturn;
    } else {
        int closestTown = -1;
        int closestDistance2 = (std::numeric_limits<int>::max)();
        type_point heroLoc = who->get_location();
        for (unsigned i = 0; i < gpGame->townPool.size(); i++) {
            if (gpGame->onSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner)) {
                type_point townLoc = gpGame->getTown(i)->get_location();
                if (heroLoc.DistanceSquared(townLoc)
                    < closestDistance2) {
                    closestDistance2
                        = heroLoc.DistanceSquared(townLoc);
                    closestTown = i;
                }
            }
        }
        selectedTown = closestTown;
    }

    if (selectedTown == -1)
        return;

    town* destination = gpGame->getTown(selectedTown);
    if (destination->occupyingHero != -1) {
        if (gpGame->isLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*g_generalText)[GENERAL_TEXT_TOWN_PORTAL_TOWN_OCCUPIED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    TeleportTo(who, destination->get_location(), traits.m_sample, false, true, false);
    destination->GiveSpells(NULL);
    who->currMobility -= cost;
    who->currMobility = ::max(who->currMobility, 0);
    who->UseSpell(who->GetManaCost(eSpellTownPortal));
    advWindow->UpdateHeroLocator(-1, true, true);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForArtifactTransportWin(
            who, destination->get_location())) {
        CheckEndGame(0);
    }
}

// E:\gamedcs\advspells.cpp:605
// Visions. Raises the caster's own visions level, posts the confirmation
// line and charges the mana; the sample runs across all of it.
DC_ADDRESS(0x0228e8, 0xdc)
MAC_ADDRESS(0x01e798, 0x138)
void advManager::Identify(TSkillMastery level)
{
    hero* who = gpGame->getCurrHero();
    SAMPLE2 sample = LoadPlaySample(akSpellTraits[eSpellVisions].m_sample);
    who->identifyLevel = level;
    if (gpGame->isLocalHuman(who->playerOwner)) {
        NormalDialog(g_generalText->GetText(GENERAL_TEXT_VISIONS_CAST),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
    who->UseSpell(who->GetManaCost(eSpellVisions));
    WaitEndSample(sample, -1);
}

// E:\gamedcs\advspells.cpp:629
// Water Walk. hero::CanWalkOnWater is the whole gate - already walking, or
// wearing the boots (artifact 0x5a), and nothing happens; aboard a boat the
// helper answers no and the spell runs.
DC_ADDRESS(0x0229c4, 0x7a)
MAC_ADDRESS(0x01e8d0, 0x128)
void advManager::WaterWalk(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellWaterWalk];
    hero* who = gpGame->getCurrHero();
    if (who->CanWalkOnWater(false))
        return;

    SAMPLE2 sample = LoadPlaySample(traits->m_sample);
    who->WalkOnWater(level);
    Reseed(0, 0);
    who->UseSpell(who->GetManaCost(eSpellWaterWalk));
    WaitEndSample(sample, -1);
}

// E:\gamedcs\advspells.cpp:654
// Disguise. The shortest of the four: set the level, charge, wait.
DC_ADDRESS(0x022a40, 0x5a)
MAC_ADDRESS(0x01e9f8, 0xc8)
void advManager::Disguise(TSkillMastery level)
{
    hero* who = gpGame->getCurrHero();
    SAMPLE2 sample = LoadPlaySample(akSpellTraits[eSpellDisguise].m_sample);
    who->disguiseLevel = level;
    who->UseSpell(who->GetManaCost(eSpellDisguise));
    WaitEndSample(sample, -1);
}

// E:\gamedcs\advspells.cpp:674
// Fly. hero::IsFlying gates it exactly as CanWalkOnWater gates Water Walk,
// but the boat case is not silent here - it gets its own refusal line, with
// the boat bit re-read for that second test. hero::Fly charges the mana
// itself.
DC_ADDRESS(0x022a9c, 0xec)
MAC_ADDRESS(0x01eac0, 0x160)
void advManager::Flight(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellFly];
    hero* who = gpGame->getCurrHero();
    if (who->IsFlying(false))
        return;

    if ((who->flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        NormalDialog(
            g_generalText->GetText(GENERAL_TEXT_SPELL_NOT_WHILE_ON_BOAT),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    SAMPLE2 sample = LoadPlaySample(traits->m_sample);
    who->Fly(level);
    Reseed(0, 0);
    WaitEndSample(sample, -1);
}

// Its three parameters do three different jobs: bIsRemoteMove means another
// machine's hero, so no map-change packet, no recentring and no fizzle -
// just re-obscure the cell; is_replay only suppresses the packet; and
// draw_changes decides whether the sample plays and whether the visibility
// scan runs at all.
VA(0x0041d930, 0x464)
DC_ADDRESS(0x022b88, 0x45c)
MAC_ADDRESS(0x01ec20, 0x4d4)
void advManager::TeleportTo(hero* who, type_point destination,
                            const char* sample_name,
                            bool bIsRemoteMove,
                            bool draw_changes,
                            bool is_replay)
{
    int oldShowIt = bShowIt;
    if (!draw_changes)
        bShowIt = 0;

    if (!bIsRemoteMove && !is_replay) {
        CMCTeleportHero mapChange(who->id, destination);
        SendMapChange(&mapChange);
        gpGame->record_teleport(who, destination);
    }

    NewmapCell* newCell = GetCell(destination);
    GetCell(who->get_location());

    unsigned char wasMobilized = bCurHeroMobile;
    SetHeroContext(who->id, 0, false, draw_changes);

    SAMPLE2 teleportSample;
    teleportSample.playSample = NULL;
    if (draw_changes || g_currentPlayer->isLocalHuman()) {
        teleportSample = LoadPlaySample(sample_name);
        CompleteDraw(false);
        if (draw_changes && !g_currentPlayer->isLocalHuman()) {
            if ((gConfig.BlackoutComputer == 0
                 && MapExtraPosAndAdjacentsSet(who->mapX, who->mapY, who->mapZ,
                                               g_mapVisibilityBit))
                || MapExtraPosAndAdjacentsSet(destination.x, destination.y,
                                              destination.z,
                                              g_mapVisibilityBit)) {
                bShowIt = 1;
            } else {
                bShowIt = 0;
            }
        }
    }
    if (bShowIt)
        HideRoute(1, 1, 1);

    if (!bIsRemoteMove) {
        if (bShowIt || g_currentPlayer->isLocalHuman()) {
            // The map view is 19x17 cells, so the origin lands nine left
            // and eight up from the arrival square.
            map_origin.x = destination.x - 9;
            map_origin.y = destination.y - 8;
            map_origin.z = destination.z;
            advWindow->SetElevationToggleImage(map_origin.z);
        }
    } else {
        who->restore_cell();
    }

    who->mapX = destination.x;
    who->mapY = destination.y;
    who->mapZ = destination.z;
    gpGame->SetVisibility(destination.x, destination.y, destination.z,
                          g_netLocalGamePos, who->GetVisibility(),
                          bIsRemoteMove);

    if ((bShowIt || g_currentPlayer->isLocalHuman())
        && !bIsRemoteMove) {
        if (bShowIt) {
            gpWindowManager->SaveFizzleSourceX(8, 8, 0x250, 0x220);
            gpAdvManager->RedrawAdvScreen(0, 0);
            gpWindowManager->FizzleForwardX(8, 8, 0x250, 0x220, -1);
            if (teleportSample.playSample != NULL)
                WaitEndSample(teleportSample, -1);
        }
    } else {
        cursorVisible = 0;
        if (bIsRemoteMove)
            who->obscure_cell();
    }

    if (!wasMobilized)
        DemobilizeCurrHero(false, draw_changes);

    if (bShowIt) {
        SetEnvironmentOrigin(get_map_center(), 1);
    }

    if (newCell->GroundSet != lastTerrain && bShowIt) {
        lastTerrain = newCell->GroundSet;
        gpSoundManager->SwitchAmbientMusic(giTerrainToMusicTrack[lastTerrain]);
    }

    Reseed(0, 0);
    if (bShowIt) {
        UpdateRadar(true, true, false, false, false);
        CompleteDraw(false);
        ForceNewHover();
    }

    bShowIt = oldShowIt;
}
