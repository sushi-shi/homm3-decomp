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
DC_LOC(47, 38)
void advManager::CheckCastSpell()
{
    if (gpGame->GetCurrHeroId() == -1)
        return;

    MobilizeCurrHero(0, false, true);
    CompleteDraw(false);
    UpdateScreen(0, 0);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    hero* currentHero = gpGame->GetCurrHero();
    {
        TSpellbookWindow spell_book_window(*currentHero, NULL,
                                   TSpellbookWindow::eContextAdventure,
                                   currentHero->get_special_terrain());
        spell_book_window.DoModal(false);
    }

    if (gpWindowManager->dialogReturn != DIALOG_RETURN_CANCEL) {
        TAdventureObjectType objectType = currentHero->getSpecialTerrainObjectType();
        if (objectType == CURSED_GROUND) {
            if (akSpellTraits[gpWindowManager->dialogReturn].m_level > 1) {
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_CURSED_GROUND_HIGH_LEVEL_SPELL],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                CastSpell(SpellID(gpWindowManager->dialogReturn));
            }
        } else if (objectType == GARRISON) {
            NormalDialog((*GameText)[GENERAL_TEXT_ANTI_MAGIC_GARRISON],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            CastSpell(SpellID(gpWindowManager->dialogReturn));
        }

        UpdBottomView(true, true, true);
    }
}

// The dispatcher, and the ONE place every adventure spell is charged from.
// Ten ascending cases; four of the arms are Dreamcast handlers inlined here
// because each has exactly this one call site. Each arm re-derives its own
// `who` because each inlined handler opens with its own
// game::GetCurrHero. The mastery is looked up with the hero's terrain read
// into a local first, and the two ViewWorld arms pass the spell parameter.
//
// Evidence: SoD 0x445290 calls get_special_terrain (0x4452b3) and the
// two-argument get_spell_level, with level at [ebp-0xc] ahead of the
// terrain at [ebp-0x10]; both ViewWorld arms push [ebp+8].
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
    int terrain = who->get_special_terrain();
    level = who->get_spell_level(whichSpell, terrain);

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
        ViewWorld(whichSpell, level);
        who->UseSpell(who->GetManaCost(whichSpell));
        break;
    case eSpellDisguise:
        Disguise(level);
        break;
    case eSpellViewAir:
        launch_sample(DATA_COMPGEN(0x006604C4, castSpellViewSample,
                                   "view.wav"),
                      -1, 3);
        ViewWorld(whichSpell, level);
        who->UseSpell(who->GetManaCost(whichSpell));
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
// but only while that square is on the displayed 19x17 adventure view) or, at
// advanced mastery and above, builds a new one.

// The old-position visibility test is what the two SLimitData clips are
// for: the boat's previous cell stays out of the fizzle when it is off the
// current view.

// The foundWater flag records the actual successful cell test while
// preserving search order and refusal side effects.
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
            NormalDialog(gText,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
            NormalDialog(
                (*GameText)[GENERAL_TEXT_SUMMON_BOAT_NO_WATER],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;

    }
    if (SRandom(1, 100) <= traits.m_mastery_bonus[level]) {
        boat* theBoat = who->find_summonable_boat();
        if (theBoat != NULL) {
            theBoat->restore_cell();
            // Only fizzle the boat's OLD square while it is in the adventure
            // view - 19 cells across and 17 down from map_origin.
            if (theBoat->mapZ == map_origin.z
                && theBoat->mapX >= map_origin.x
                && theBoat->mapX < map_origin.x + 19
                && theBoat->mapY >= map_origin.y
                && theBoat->mapY < map_origin.y + 17) {
                SLimitData boat_limits(
                    32 * (theBoat->mapX - map_origin.x) - 32,
                    32 * (theBoat->mapY - map_origin.y) - 32,
                    32 * (theBoat->mapX - map_origin.x) + 96,
                    32 * (theBoat->mapY - map_origin.y) + 64);
                boat_limits.Clip(mapLimits);
                gpWindowManager->SaveFizzleSourceX(boat_limits);
                CompleteDraw(false);
                gpWindowManager->FizzleForwardX(boat_limits, -1);
            }
            theBoat->mapX = x;
            theBoat->mapY = y;
            theBoat->mapZ = who->mapZ;
            theBoat->obscure_cell();
        } else {
            if (level < eMasteryAdvanced
                || gpGame->CreateBoat(x, y, who->mapZ, who->playerOwner, false, 0)
                       < 0) {
                if (gpGame->IsLocalHuman(who->playerOwner)) {
                    NormalDialog(
                        (*GameText)[GENERAL_TEXT_SUMMON_BOAT_NONE_AVAILABLE],
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                }
                return;
            }
        }

        SLimitData boat_limits(
            32 * (x - map_origin.x) - 32, 32 * (y - map_origin.y) - 32,
            32 * (x - map_origin.x) + 96, 32 * (y - map_origin.y) + 64);
        boat_limits.Clip(mapLimits);

        SAMPLE2 sample = LoadPlaySample(traits.m_sample);
        gpWindowManager->SaveFizzleSourceX(boat_limits);
        CompleteDraw(false);
        gpWindowManager->FizzleForwardX(boat_limits, -1);
        UpdateScreen(0, 0);
        Reseed(0, 0);
        WaitEndSample(sample, -1);
    } else if (gpGame->IsLocalHuman(who->playerOwner)) {
        sprintf(gText,
                (*GameText)[GENERAL_TEXT_SUMMON_BOAT_FAILED_FORMAT],
                who->name);
        NormalDialog(gText,
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    who->UseSpell(who->GetManaCost(eSpellSummonBoat));
}

VA(0x0041cdf0, 0x29D)
DC_ADDRESS(0x022054, 0x206)
MAC_ADDRESS(0x01d9b4, 0x310)  // anchor-vtable TSkuttleBoatWindow ctor/dtor
DC_LOC(328, 61)
void advManager::SkuttleBoat(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellScuttleBoat];

    {
        TSkuttleBoatWindow skuttle_window;
        skuttle_window.DoModal(false);
    }

    if (gpWindowManager->dialogReturn == 0) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_ADVENTURE_SPELL_NO_TARGET],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    hero* who = gpGame->GetCurrHero();

    if (SRandom(1, 100)
        <= akSpellTraits[eSpellScuttleBoat].m_mastery_bonus[level]) {
        // The CONST get_map_center overload
        // (?get_map_center@advManager@@QBE...).
        NewmapCell* cell = GetCell(get_mouse_map_point());
        boat& theBoat = gpGame->boatPool[cell->extraInfo];
        theBoat.restore_cell();

        // The fizzle covers the boat's sprite footprint: one cell of slack
        // left and above, three cells wide and two deep, in 32-pixel map
        // cells relative to map_origin.
        SLimitData boat_limits(
            32 * (theBoat.mapX - map_origin.x) - 32,
            32 * (theBoat.mapY - map_origin.y) - 32,
            32 * (theBoat.mapX - map_origin.x) + 96,
            32 * (theBoat.mapY - map_origin.y) + 64);
        boat_limits.Clip(mapLimits);

        SAMPLE2 sample = LoadPlaySample(traits.m_sample);
        gpWindowManager->SaveFizzleSourceX(boat_limits);
        CompleteDraw(false);
        gpWindowManager->FizzleForwardX(boat_limits, -1);
        theBoat.allocated = 0;
        Reseed(0, 0);
        WaitEndSample(sample, -1);
    } else {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            sprintf(gText,
                    (*GameText)[GENERAL_TEXT_SCUTTLE_BOAT_FAILED_FORMAT],
                    who->name);
            NormalDialog(gText,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
    }

    who->UseSpell(who->GetManaCost(eSpellScuttleBoat));
}

// The handler order SkuttleBoat / DimensionDoor / TownGate follows the
// Dreamcast's own advspells.cpp line order. The four small DC handlers
// between TownGate and TeleportTo (Identify, WaterWalk, Disguise, Flight)
// are inlined into CastSpell; hero::Fly is Flight's own body.
// DC398 names GetCurrHero, DC414 the one-argument get_spell_level (SoD
// 0x446204 calls it inside the limit test, with no local),
// DC425..427 the scoped doorWin, and DC462 one-argument GetManaCost.
// The traits reference and mastery parameter retain their recorded types.
VA(0x0041d090, 0x2C6)
DC_ADDRESS(0x02225c, 0x2b4)
MAC_ADDRESS(0x01dcc4, 0x404)  // anchor-vtable TDimensionDoorWindow ctor/dtor + anchor-callee TeleportTo
DC_LOC(397, 80)
void advManager::DimensionDoor(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellDimensionDoor];
    hero* who = gpGame->GetCurrHero();
    if (who->currMobility <= 0) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (who->dWalkSpellsCast
        >= traits.m_mastery_bonus[who->get_spell_level(eSpellDimensionDoor)]) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            sprintf(gText,
                    (*GameText)[GENERAL_TEXT_DIMENSION_DOOR_LIMIT_FORMAT],
                    who->name);
            NormalDialog(gText,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    {
        TDimensionDoorWindow doorWin;
        doorWin.DoModal(false);
    }

    type_point destination = get_mouse_map_point();
    if (destination.is_valid() && gpWindowManager->dialogReturn == 1) {
        NewmapCell* cell = GetCell(destination);
        if (((who->flags & hero::HERO_FLAG_IN_BOAT) != 0
             && cell->GroundSet != eTerrainWater)
            || ((who->flags & hero::HERO_FLAG_IN_BOAT) == 0
                && cell->GroundSet == eTerrainWater)) {
            if (gpGame->IsLocalHuman(who->playerOwner)) {
                NormalDialog(
                    (*GameText)[GENERAL_TEXT_DIMENSION_DOOR_BLOCKED],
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
        (*GameText)[GENERAL_TEXT_ADVENTURE_SPELL_NO_TARGET],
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
VA(0x0041d360, 0x5C8)
DC_ADDRESS(0x022510, 0x3d6)
MAC_ADDRESS(0x01e0c8, 0x6c0)  // anchor-vtable TTownGateWindow ctor/dtor
DC_LOC(485, 112)
void advManager::TownGate(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[eSpellTownPortal];
    const int movement_cost[4] = {300, 300, 300, 200};
    hero* who = gpGame->GetCurrHero();
    int selectedTown = -1;

    if (who->currMobility < movement_cost[level]) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
            NormalDialog(
                (*GameText)[GENERAL_TEXT_TOWN_PORTAL_NO_TOWN],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if ((who->flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_SPELL_NOT_FROM_BOAT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (level >= eMasteryAdvanced) {
        TTownGateWindow TGWindow(true);
        for (unsigned i = 0; i < gpGame->townPool.size(); i++) {
            if (gpGame->OnSameTeam(who->playerOwner, gpGame->townPool[i].playerOwner)) {
                int townId = i;
                if (gpGame->GetTown(townId)->occupyingHero == -1) {
                    TGWindow.AddTown(townId);
                }
            }
        }
        TGWindow.DoModal();
        selectedTown = gpWindowManager->dialogReturn;
    } else {
        int closest_town = -1;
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

    if (selectedTown == -1)
        return;

    town* destination = gpGame->GetTown(selectedTown);
    if (destination->occupyingHero != -1) {
        if (gpGame->IsLocalHuman(who->playerOwner)) {
            NormalDialog(
                (*GameText)[GENERAL_TEXT_TOWN_PORTAL_TOWN_OCCUPIED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    TeleportTo(who, destination->get_location(), traits.m_sample, false, true, false);
    destination->GiveSpells(NULL);
    who->currMobility -= movement_cost[level];
    who->currMobility = ::max(who->currMobility, 0);
    who->UseSpell(who->GetManaCost(eSpellTownPortal));
    advWindow->UpdateHeroLocator(-1, true, true);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForArtifactTransportWin(
            who, destination->get_location())) {
        CheckEndGame(0);
    }
}

// Visions. Raises the caster's own visions level, posts the confirmation
// line and charges the mana; the sample runs across all of it.
DC_ADDRESS(0x0228e8, 0xdc)
MAC_ADDRESS(0x01e798, 0x138)
DC_LOC(605, 16)
void advManager::Identify(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellVisions];
    hero* who = gpGame->GetCurrHero();
    SAMPLE2 sample = LoadPlaySample(traits->m_sample);
    // SoD 3.1 /Od calls hero::set_identify_level here (0x446d3f -> 0x446df0).
    // The inline setter is held back: declaring it in hero.h moves
    // TCampaignBrief's constructor in Complete (see od-structure.md).
    who->identifyLevel = level;
    if (gpGame->IsLocalHuman(who->playerOwner)) {
        NormalDialog((*GameText)[GENERAL_TEXT_VISIONS_CAST],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
    who->UseSpell(who->GetManaCost(eSpellVisions));
    WaitEndSample(sample, -1);
}

// Water Walk. hero::CanWalkOnWater is the whole gate - already walking, or
// wearing the boots (artifact 0x5a), and nothing happens; aboard a boat the
// helper answers no and the spell runs.
DC_ADDRESS(0x0229c4, 0x7a)
MAC_ADDRESS(0x01e8d0, 0x128)
DC_LOC(629, 17)
void advManager::WaterWalk(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellWaterWalk];
    hero* who = gpGame->GetCurrHero();
    if (who->CanWalkOnWater(false))
        return;

    SAMPLE2 sample = LoadPlaySample(traits->m_sample);
    who->WalkOnWater(level);
    Reseed(0, 0);
    who->UseSpell(who->GetManaCost(eSpellWaterWalk));
    WaitEndSample(sample, -1);
}

// Disguise. The shortest of the four: set the level, charge, wait.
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
    WaitEndSample(sample, -1);
}

// Fly. hero::IsFlying gates it exactly as CanWalkOnWater gates Water Walk,
// but the boat case is not silent here - it gets its own refusal line, with
// the boat bit re-read for that second test. hero::Fly charges the mana
// itself.
DC_ADDRESS(0x022a9c, 0xec)
MAC_ADDRESS(0x01eac0, 0x160)
DC_LOC(674, 20)
void advManager::Flight(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[eSpellFly];
    hero* who = gpGame->GetCurrHero();
    if (who->IsFlying(false))
        return;

    if ((who->flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        NormalDialog(
            (*GameText)[GENERAL_TEXT_SPELL_NOT_WHILE_ON_BOAT],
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
    SetHeroContext(who->id, 0, false, draw_changes);

    SAMPLE2 teleport_sample;
    teleport_sample.playSample = NULL;
    if (draw_changes || gpCurPlayer->IsLocalHuman()) {
        teleport_sample = LoadPlaySample(sample_name);
        CompleteDraw(false);
        if (draw_changes && !gpCurPlayer->IsLocalHuman()) {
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
    }
    if (bShowIt)
        HideRoute(1, 1, 1);

    if (!bIsRemoteMove) {
        if (bShowIt || gpCurPlayer->IsLocalHuman()) {
            // The map view is 19x17 cells, so the origin lands nine left
            // and eight up from the arrival square.
            map_origin.x = destination.x - 9;
            map_origin.y = destination.y - 8;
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
            int fizzleWidth = 0x250;
            int fizzleHeight = 0x220;
            gpWindowManager->SaveFizzleSourceX(8, 8, fizzleWidth,
                                               fizzleHeight);
            gpAdvManager->RedrawAdvScreen(false, false);
            gpWindowManager->FizzleForwardX(8, 8, fizzleWidth, fizzleHeight,
                                            -1);
            if (teleport_sample.playSample != NULL)
                WaitEndSample(teleport_sample, -1);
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

    Reseed(0, 0);
    if (bShowIt) {
        UpdateRadar(true, true, false, false, false);
        CompleteDraw(false);
        ForceNewHover();
    }

    bShowIt = bOldShowIt;
}
