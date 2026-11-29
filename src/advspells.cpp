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
void advManager::checkCastSpell()
{
    if (g_game->getCurrHeroId() == -1)
        return;

    mobilizeCurrHero(0, false, true);
    completeDraw(false);
    updateScreen(0, 0);
    g_mouseManager->setPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);

    hero* currentHero = g_game->getCurrHero();
    {
        TSpellbookWindow spellBookWindow(*currentHero, NULL,
                                   TSpellbookWindow::eContextAdventure,
                                   currentHero->getSpecialTerrain());
        spellBookWindow.doModal(false);
    }

    if (g_windowManager->m_dialogReturn == DIALOG_RETURN_CANCEL)
        return;

    TAdventureObjectType objectType = currentHero->getSpecialTerrainObjectType();
    if (objectType == CURSED_GROUND) {
        if (akSpellTraits[g_windowManager->m_dialogReturn].m_level > 1) {
            normalDialog(
                g_generalText->GetText(GENERAL_TEXT_CURSED_GROUND_HIGH_LEVEL_SPELL),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            castSpell(g_windowManager->m_dialogReturn);
        }
    } else if (objectType == GARRISON) {
        normalDialog(g_generalText->GetText(GENERAL_TEXT_GARRISON_ADVENTURE_SPELL),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        castSpell(g_windowManager->m_dialogReturn);
    }

    updBottomView(1, 1, 1);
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
void advManager::castSpell(SpellID whichSpell)
{
    hero* who = g_game->getCurrHero();
    if (who == NULL)
        return;

    TSkillMastery level = who->getSpellLevel(whichSpell);

    switch (whichSpell) {
    case SPELL_SUMMON_BOAT:
        summonBoat(level);
        break;
    case SPELL_SCUTTLE_BOAT:
        skuttleBoat(level);
        break;
    case SPELL_VISIONS:
        identify(level);
        break;
    case SPELL_VIEW_EARTH:
        launchSample(DATA_COMPGEN(0x006604C4, castSpellViewSample,
                                   "view.wav"),
                      -1, 3);
        viewWorld(SPELL_VIEW_EARTH, level);
        who->useSpell(who->getManaCost(SPELL_VIEW_EARTH));
        break;
    case SPELL_DISGUISE:
        disguise(level);
        break;
    case SPELL_VIEW_AIR:
        launchSample(DATA_COMPGEN(0x006604C4, castSpellViewSample,
                                   "view.wav"),
                      -1, 3);
        viewWorld(SPELL_VIEW_AIR, level);
        who->useSpell(who->getManaCost(SPELL_VIEW_AIR));
        break;
    case SPELL_FLY:
        flight(level);
        break;
    case SPELL_WATER_WALK:
        waterWalk(level);
        break;
    case SPELL_DIMENSION_DOOR:
        dimensionDoor(level);
        break;
    case SPELL_TOWN_PORTAL:
        townGate(level);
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
void advManager::summonBoat(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[SPELL_SUMMON_BOAT];

    hero* who = g_game->getCurrHero();
    if (who == NULL)
        return;

    type_point point = who->getLocation();
    if (getCell(point)->m_groundSet == eTerrainWater) {
        if (g_game->isLocalHuman(who->m_owner)) {
            sprintf(g_text,
                    (*g_generalText)[GENERAL_TEXT_SUMMON_BOAT_ALREADY_AT_SEA_FORMAT],
                    who->m_name);
            normalDialog(g_text,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    int x;
    int y;
    int direction;
    bool foundWater = false;
    for (direction = 0; direction < MAP_DIRECTION_COUNT; direction++) {
        x = who->m_x + g_normalDirTable[direction].m_x;
        y = who->m_y + g_normalDirTable[direction].m_y;
        if (x >= 0 && x < g_mapWidth && y >= 0
            && y < g_mapHeight) {
            NewmapCell* cell = getCell(type_point(x, y, who->m_z));
            if (cell->m_typeValue == 0 && cell->m_groundSet == eTerrainWater) {
                foundWater = true;
                break;
            }
        }
    }
    if (!foundWater) {
        if (g_game->isLocalHuman(who->m_owner)) {
            normalDialog(
                (*g_generalText)[GENERAL_TEXT_SUMMON_BOAT_NO_WATER],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;

    }
    if (sRandom(1, 100) <= traits.m_mastery_bonus[level]) {
        boat* theBoat = who->findSummonableBoat();
        if (theBoat != NULL) {
            theBoat->restoreCell();
            // Only fizzle the boat's OLD square while it is on the radar
            // window - 19 cells across and 17 down from radarOrigin.
            if (theBoat->m_z == m_radarOrigin.m_z
                && theBoat->m_x >= m_radarOrigin.m_x
                && theBoat->m_x < m_radarOrigin.m_x + 19
                && theBoat->m_y >= m_radarOrigin.m_y
                && theBoat->m_y < m_radarOrigin.m_y + 17) {
                SLimitData boatLimits(32 * (theBoat->m_x - m_radarOrigin.m_x) - 32, 32 * (theBoat->m_y - m_radarOrigin.m_y) - 32,
                                      32 * ((theBoat->m_x - m_radarOrigin.m_x) + 3), 32 * ((theBoat->m_y - m_radarOrigin.m_y) + 2));
                boatLimits.clip(g_advMapViewLimits);
                g_windowManager->saveFizzleSourceX(boatLimits);
                completeDraw(false);
                g_windowManager->fizzleForwardX(boatLimits, -1);
            }
            theBoat->m_x = x;
            theBoat->m_y = y;
            theBoat->m_z = who->m_z;
            theBoat->obscureCell();
        } else {
            if (level < eMasteryAdvanced
                || g_game->createBoat(x, y, who->m_z, who->m_owner, false, 0)
                       < 0) {
                if (g_game->isLocalHuman(who->m_owner)) {
                    normalDialog(
                        (*g_generalText)[GENERAL_TEXT_SUMMON_BOAT_NONE_AVAILABLE],
                        NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                }
                return;
            }
        }

        SLimitData boatLimits(((x - m_radarOrigin.m_x) - 1) * 32, ((y - m_radarOrigin.m_y) - 1) * 32,
                              ((x - m_radarOrigin.m_x) + 3) * 32, ((y - m_radarOrigin.m_y) + 2) * 32);
        boatLimits.clip(g_advMapViewLimits);

        SAMPLE2 sample = loadPlaySample(traits.m_sample);
        g_windowManager->saveFizzleSourceX(boatLimits);
        completeDraw(false);
        g_windowManager->fizzleForwardX(boatLimits, -1);
        updateScreen(0, 0);
        reseed(0, 0);
        waitEndSample(sample, -1);
    } else if (g_game->isLocalHuman(who->m_owner)) {
        sprintf(g_text,
                (*g_generalText)[GENERAL_TEXT_SUMMON_BOAT_FAILED_FORMAT],
                who->m_name);
        normalDialog(g_text,
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    who->useSpell(who->getManaCost(SPELL_SUMMON_BOAT));
}

// E:\gamedcs\advspells.cpp:328
VA(0x0041cdf0, 0x29D)
DC_ADDRESS(0x022054, 0x206)
MAC_ADDRESS(0x01d9b4, 0x310)  // anchor-vtable TSkuttleBoatWindow ctor/dtor
void advManager::skuttleBoat(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[SPELL_SCUTTLE_BOAT];

    {
        TSkuttleBoatWindow skuttleWindow;
        skuttleWindow.doModal(false);
    }

    if (g_windowManager->m_dialogReturn == 0) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_ADVENTURE_SPELL_NO_TARGET),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    hero* who = g_game->getCurrHero();

    if (sRandom(1, 100)
        <= akSpellTraits[SPELL_SCUTTLE_BOAT].m_mastery_bonus[level]) {
        // The CONST get_map_center overload
        // (?get_map_center@advManager@@QBE...).
        boat& theBoat = *g_game->getBoat(
            getCell(get_mouse_map_point())
                ->m_extraInfo);
        theBoat.restoreCell();

        // The fizzle covers the boat's sprite footprint: one cell of slack
        // left and above, three cells wide and two deep, in 32-pixel map
        // cells relative to the current radar origin.
        SLimitData boatLimits(
            32 * (theBoat.m_x - m_radarOrigin.m_x) - 32,
            32 * (theBoat.m_y - m_radarOrigin.m_y) - 32,
            32 * (theBoat.m_x - m_radarOrigin.m_x + 3),
            32 * (theBoat.m_y - m_radarOrigin.m_y + 2));
        boatLimits.clip(g_advMapViewLimits);

        SAMPLE2 sample = loadPlaySample(traits.m_sample);
        g_windowManager->saveFizzleSourceX(boatLimits);
        completeDraw(false);
        g_windowManager->fizzleForwardX(boatLimits, -1);
        theBoat.m_allocated = 0;
        reseed(0, 0);
        waitEndSample(sample, -1);
    } else {
        if (g_game->isLocalHuman(who->m_owner)) {
            sprintf(g_text,
                    (*g_generalText)[GENERAL_TEXT_SCUTTLE_BOAT_FAILED_FORMAT],
                    who->m_name);
            normalDialog(g_text,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
    }

    who->useSpell(who->getManaCost(SPELL_SCUTTLE_BOAT));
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
void advManager::dimensionDoor(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[SPELL_DIMENSION_DOOR];
    hero* who = g_game->getCurrHero();
    if (who->m_movePoints <= 0) {
        if (g_game->isLocalHuman(who->m_owner)) {
            normalDialog(
                (*g_generalText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    TSkillMastery mastery = who->getSpellLevel(SPELL_DIMENSION_DOOR);
    if (who->m_dWalkSpellsCast >= traits.m_mastery_bonus[mastery]) {
        if (g_game->isLocalHuman(who->m_owner)) {
            sprintf(g_text,
                    (*g_generalText)[GENERAL_TEXT_DIMENSION_DOOR_LIMIT_FORMAT],
                    who->m_name);
            normalDialog(g_text,
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    {
        TDimensionDoorWindow doorWin;
        doorWin.doModal(false);
    }

    type_point destination = get_mouse_map_point();
    if (destination.isValid() && g_windowManager->m_dialogReturn == 1) {
        NewmapCell* cell = getCell(destination);
        if (((who->m_flags & hero::HERO_FLAG_IN_BOAT) != 0
             && cell->m_groundSet != eTerrainWater)
            || ((who->m_flags & hero::HERO_FLAG_IN_BOAT) == 0
                && cell->m_groundSet == eTerrainWater)) {
            if (g_game->isLocalHuman(who->m_owner)) {
                normalDialog(
                    (*g_generalText)[GENERAL_TEXT_DIMENSION_DOOR_BLOCKED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            }
            updateRadar(true, true, false, false, false);
        } else {
            teleportTo(who, destination, traits.m_sample, false, true, false);
        }
        who->m_movePoints -= level == eMasteryExpert ? 200 : 300;
        if (who->m_movePoints < 0)
            who->m_movePoints = 0;
        who->useSpell(who->getManaCost(SPELL_DIMENSION_DOOR));
        m_advWindow->updateHeroLocator(-1, true, true);
        reseed(0, 0);
        ++who->m_dWalkSpellsCast;
        return;
    }

    updateRadar(true, true, false, false, false);
    normalDialog(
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
// The AddTown call is TTownGateWindow::addTown, a member call with one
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
void advManager::townGate(TSkillMastery level)
{
    const TSpellTraits& traits = akSpellTraits[SPELL_TOWN_PORTAL];
    const int movementCost[4] = {300, 300, 300, 200};
    hero* who = g_game->getCurrHero();

    int cost = movementCost[level];
    if (who->m_movePoints < cost) {
        if (g_game->isLocalHuman(who->m_owner)) {
            normalDialog(
                (*g_generalText)[GENERAL_TEXT_SPELL_NEEDS_MOVEMENT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    int numTowns = 0;
    for (unsigned i = 0; i < g_game->m_towns.size(); i++) {
        if (g_game->onSameTeam(who->m_owner, g_game->m_towns[i].m_owner))
            numTowns++;
    }
    if (numTowns == 0) {
        if (g_game->isLocalHuman(who->m_owner)) {
            normalDialog(
                (*g_generalText)[GENERAL_TEXT_TOWN_PORTAL_NO_TOWN],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if ((who->m_flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        if (g_game->isLocalHuman(who->m_owner)) {
            normalDialog(
                (*g_generalText)[GENERAL_TEXT_SPELL_NOT_FROM_BOAT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    int selectedTown;
    if (level >= eMasteryAdvanced) {
        TTownGateWindow tgWindow(true);
        for (unsigned i = 0; i < g_game->m_towns.size(); i++) {
            if (g_game->onSameTeam(who->m_owner, g_game->m_towns[i].m_owner)) {
                if (g_game->getTown(i)->m_visitingHeroId == -1) {
                    tgWindow.addTown(i);
                }
            }
        }
        tgWindow.doModal();
        selectedTown = g_windowManager->m_dialogReturn;
    } else {
        int closestTown = -1;
        int closestDistance2 = (std::numeric_limits<int>::max)();
        type_point heroLoc = who->getLocation();
        for (unsigned i = 0; i < g_game->m_towns.size(); i++) {
            if (g_game->onSameTeam(who->m_owner, g_game->m_towns[i].m_owner)) {
                type_point townLoc = g_game->getTown(i)->getLocation();
                if (heroLoc.distanceSquared(townLoc)
                    < closestDistance2) {
                    closestDistance2
                        = heroLoc.distanceSquared(townLoc);
                    closestTown = i;
                }
            }
        }
        selectedTown = closestTown;
    }

    if (selectedTown == -1)
        return;

    town* destination = g_game->getTown(selectedTown);
    if (destination->m_visitingHeroId != -1) {
        if (g_game->isLocalHuman(who->m_owner)) {
            normalDialog(
                (*g_generalText)[GENERAL_TEXT_TOWN_PORTAL_TOWN_OCCUPIED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    teleportTo(who, destination->getLocation(), traits.m_sample, false, true, false);
    destination->giveSpells(NULL);
    who->m_movePoints -= cost;
    who->m_movePoints = ::max(who->m_movePoints, 0);
    who->useSpell(who->getManaCost(SPELL_TOWN_PORTAL));
    m_advWindow->updateHeroLocator(-1, true, true);
    if (g_game->m_mapHeader.m_victoryCondition.checkForArtifactTransportWin(
            who, destination->getLocation())) {
        checkEndGame(0);
    }
}

// E:\gamedcs\advspells.cpp:605
// Visions. Raises the caster's own visions level, posts the confirmation
// line and charges the mana; the sample runs across all of it.
DC_ADDRESS(0x0228e8, 0xdc)
MAC_ADDRESS(0x01e798, 0x138)
void advManager::identify(TSkillMastery level)
{
    hero* who = g_game->getCurrHero();
    SAMPLE2 sample = loadPlaySample(akSpellTraits[SPELL_VISIONS].m_sample);
    who->m_identifyLevel = level;
    if (g_game->isLocalHuman(who->m_owner)) {
        normalDialog(g_generalText->GetText(GENERAL_TEXT_VISIONS_CAST),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
    who->useSpell(who->getManaCost(SPELL_VISIONS));
    waitEndSample(sample, -1);
}

// E:\gamedcs\advspells.cpp:629
// Water Walk. hero::CanWalkOnWater is the whole gate - already walking, or
// wearing the boots (artifact 0x5a), and nothing happens; aboard a boat the
// helper answers no and the spell runs.
DC_ADDRESS(0x0229c4, 0x7a)
MAC_ADDRESS(0x01e8d0, 0x128)
void advManager::waterWalk(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[SPELL_WATER_WALK];
    hero* who = g_game->getCurrHero();
    if (who->canWalkOnWater(false))
        return;

    SAMPLE2 sample = loadPlaySample(traits->m_sample);
    who->walkOnWater(level);
    reseed(0, 0);
    who->useSpell(who->getManaCost(SPELL_WATER_WALK));
    waitEndSample(sample, -1);
}

// E:\gamedcs\advspells.cpp:654
// Disguise. The shortest of the four: set the level, charge, wait.
DC_ADDRESS(0x022a40, 0x5a)
MAC_ADDRESS(0x01e9f8, 0xc8)
void advManager::disguise(TSkillMastery level)
{
    hero* who = g_game->getCurrHero();
    SAMPLE2 sample = loadPlaySample(akSpellTraits[SPELL_DISGUISE].m_sample);
    who->m_disguiseLevel = level;
    who->useSpell(who->getManaCost(SPELL_DISGUISE));
    waitEndSample(sample, -1);
}

// E:\gamedcs\advspells.cpp:674
// Fly. hero::IsFlying gates it exactly as CanWalkOnWater gates Water Walk,
// but the boat case is not silent here - it gets its own refusal line, with
// the boat bit re-read for that second test. hero::Fly charges the mana
// itself.
DC_ADDRESS(0x022a9c, 0xec)
MAC_ADDRESS(0x01eac0, 0x160)
void advManager::flight(TSkillMastery level)
{
    const TSpellTraits* traits = &akSpellTraits[SPELL_FLY];
    hero* who = g_game->getCurrHero();
    if (who->isFlying(false))
        return;

    if ((who->m_flags & hero::HERO_FLAG_IN_BOAT) != 0) {
        normalDialog(
            g_generalText->GetText(GENERAL_TEXT_SPELL_NOT_WHILE_ON_BOAT),
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    SAMPLE2 sample = loadPlaySample(traits->m_sample);
    who->fly(level);
    reseed(0, 0);
    waitEndSample(sample, -1);
}

// Its three parameters do three different jobs: bIsRemoteMove means another
// machine's hero, so no map-change packet, no recentring and no fizzle -
// just re-obscure the cell; is_replay only suppresses the packet; and
// draw_changes decides whether the sample plays and whether the visibility
// scan runs at all.
VA(0x0041d930, 0x464)
DC_ADDRESS(0x022b88, 0x45c)
MAC_ADDRESS(0x01ec20, 0x4d4)
void advManager::teleportTo(hero* who, type_point destination,
                            const char* sampleName,
                            bool isRemoteMove,
                            bool drawChanges,
                            bool isReplay)
{
    int oldShowIt = g_completeDrawEnabled;
    if (!drawChanges)
        g_completeDrawEnabled = 0;

    if (!isRemoteMove && !isReplay) {
        CMCTeleportHero mapChange(who->m_id, destination);
        sendMapChange(&mapChange);
        g_game->recordTeleport(who, destination);
    }

    NewmapCell* newCell = getCell(destination);
    getCell(who->getLocation());

    unsigned char wasMobilized = m_curHeroMobile;
    setHeroContext(who->m_id, 0, false, drawChanges);

    SAMPLE2 teleportSample;
    teleportSample.m_playSample = NULL;
    if (drawChanges || g_currentPlayer->isLocalHuman()) {
        teleportSample = loadPlaySample(sampleName);
        completeDraw(false);
        if (drawChanges && !g_currentPlayer->isLocalHuman()) {
            if ((g_config.m_blackoutComputer == 0
                 && mapExtraPosAndAdjacentsSet(who->m_x, who->m_y, who->m_z,
                                               g_mapVisibilityBit))
                || mapExtraPosAndAdjacentsSet(destination.m_x, destination.m_y,
                                              destination.m_z,
                                              g_mapVisibilityBit)) {
                g_completeDrawEnabled = 1;
            } else {
                g_completeDrawEnabled = 0;
            }
        }
    }
    if (g_completeDrawEnabled)
        hideRoute(1, 1, 1);

    if (!isRemoteMove) {
        if (g_completeDrawEnabled || g_currentPlayer->isLocalHuman()) {
            // The map view is 19x17 cells, so the origin lands nine left
            // and eight up from the arrival square.
            m_radarOrigin.m_x = destination.m_x - 9;
            m_radarOrigin.m_y = destination.m_y - 8;
            m_radarOrigin.m_z = destination.m_z;
            m_advWindow->setElevationToggleImage(m_radarOrigin.m_z);
        }
    } else {
        who->restoreCell();
    }

    who->m_x = destination.m_x;
    who->m_y = destination.m_y;
    who->m_z = destination.m_z;
    g_game->setVisibility(destination.m_x, destination.m_y, destination.m_z,
                          g_netLocalGamePos, who->getVisibility(),
                          isRemoteMove);

    if ((g_completeDrawEnabled || g_currentPlayer->isLocalHuman())
        && !isRemoteMove) {
        if (g_completeDrawEnabled) {
            g_windowManager->saveFizzleSourceX(8, 8, 0x250, 0x220);
            g_advManager->redrawAdvScreen(0, 0);
            g_windowManager->fizzleForwardX(8, 8, 0x250, 0x220, -1);
            if (teleportSample.m_playSample != NULL)
                waitEndSample(teleportSample, -1);
        }
    } else {
        m_drawCursor = 0;
        if (isRemoteMove)
            who->obscureCell();
    }

    if (!wasMobilized)
        demobilizeCurrHero(false, drawChanges);

    if (g_completeDrawEnabled) {
        setEnvironmentOrigin(getMapCenter(), 1);
    }

    if (newCell->m_groundSet != m_lastTerrain && g_completeDrawEnabled) {
        m_lastTerrain = newCell->m_groundSet;
        g_soundManager->switchAmbientMusic(g_terrainMusicIds[m_lastTerrain]);
    }

    reseed(0, 0);
    if (g_completeDrawEnabled) {
        updateRadar(true, true, false, false, false);
        completeDraw(false);
        forceNewHover();
    }

    g_completeDrawEnabled = oldShowIt;
}
