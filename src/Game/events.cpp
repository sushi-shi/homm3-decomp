#include "text.h"
#include "terrain.h"
#include "va.h"
#include "includes.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#include "events.h"

#include "advmgr.h"
#include "advmgr_objects.h"
#include "ai_combat.h"
#include "ai_player.h"
#include "cmbtmgr.h"
#include "command.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "cursor.h"
#include "exec.h"
#include "game.h"
#include "global.h"
#include "hillfortwindow.h"
#include "homm3_quotient.h"
#include "kb.h"
#include "kbwin.h"
#include "misc.h"
#include "mousemgr.h"
#include "philai.h"
#include "recruit.h"
#include "remote.h"
#include "remotedlg.h"
#include "resourcemanager.h"
#include "sacrifice_window.h"
#include "soundmgr.h"
#include "swapmgr.h"
#include "textresource.h"
#include "townmgr.h"
#include "tradpost.h"
#include "university_window.h"
#include "winmgr.h"

// The three adventure text resources events.obj loads at startup, in
// retail .bss order. Names are the Dreamcast's own loader names carried
// onto the cells each loader stores into; PROVISIONAL as spellings, but
// the identity is byte-proven - 0x49e0e0 stores the ResourceManager
// return for "advevent.txt" (0x677710) into 0x696a18 and every one of
// the 194 references to that cell is inside events.obj's link bracket.
// Dreamcast publishes all five as external globals of events.obj:
// AdventureEventText, RandomSignText, gArtifactEvent, ArtifactEventText and
// cRandomSignText.
DATA(0x00696a18) const TTextResource* AdventureEventText;
DATA(0x00696a1c) const TTextResource* RandomSignText;
DATA(0x00696a2c) const char* gArtifactEvent[kNumArtifacts];
DATA(0x00696c70) const TTextResource* ArtifactEventText;
DATA(0x00696c74) const char* cRandomSignText[25];

VA(0x0049e0e0, 0x15)
DC_ADDRESS(0x09028c, 0x24)
MAC_ADDRESS(0x0a9368, 0x48)
OD_ADDRESS(0x516500, 0x31)
DC_LOC(61, 5)
bool InitializeAdventureEventText()
{
    AdventureEventText = ResourceManager::GetText(
        DATA_COMPGEN(0x00677710, advEventTextName, "advevent.txt"));
    if (!AdventureEventText)
        return false;
    return true;
}

VA(0x0049e100, 0x33)
DC_ADDRESS(0x0902b0, 0x4a)
MAC_ADDRESS(0x0a93b0, 0xa0)
OD_ADDRESS(0x516540, 0x67)
DC_LOC(265, 12)
bool InitializeArtifactEventText()
{
    ArtifactEventText = ResourceManager::GetText(
        DATA_COMPGEN(0x00677720, artEventTextName, "artevent.txt"));
    if (!ArtifactEventText)
        return false;
    for (int i = 0; i < kNumArtifacts; i++)
        gArtifactEvent[i] = ArtifactEventText->GetText(i);
    return true;
}

VA(0x0049e140, 0x30)
DC_ADDRESS(0x0902fc, 0x4a)
MAC_ADDRESS(0x0a9450, 0xa0)
OD_ADDRESS(0x5165c0, 0x64)
DC_LOC(284, 12)
bool InitializeRandomSignText()
{
    RandomSignText = ResourceManager::GetText(
        DATA_COMPGEN(0x00677730, randomSignTextName, "randsign.txt"));
    if (!RandomSignText)
        return false;
    for (int i = 0; i < 25; i++)
        cRandomSignText[i] = RandomSignText->GetText(i);
    return true;
}

// FizzleCenter is inlined here, as in HeroLoses.
VA(0x0049e170, 0x16E)
DC_ADDRESS(0x090348, 0x6a)
MAC_ADDRESS(0x0a94f0, 0x90)
OD_ADDRESS(0x516640, 0x82)
DC_LOC(300, 15)
void advManager::EraseAndFizzle(NewmapCell* eventCell, type_point point,
                                int fizzleSound)
{
    bool OldCyclingValue = ColorCyclingEnabled;
    ColorCyclingEnabled = false;
    bool savedPause = animCtrPaused;
    animCtrPaused = true;

    CompleteDraw(false);
    UpdateScreen(0, 0);
    EraseObj(eventCell, point, true);
    FizzleCenter(fizzleSound);

    animCtrPaused = savedPause;
    ColorCyclingEnabled = OldCyclingValue;
}

// DC 320 reads the signed shipyard owner byte directly, and 330 reads
// the unsigned boat-coordinate bytes for type_point's constructor.
// Mac 0xa95b8..0xa95c0 and 0xa961c..0xa9648 retain those field accesses.
// The only DC local is boat_point; the ShipyardInfo fields are read directly.
// CreateBoat takes its level from the point parameter.
VA(0x0049e2e0, 0x38B)
DC_ADDRESS(0x0903b4, 0x2a4)
MAC_ADDRESS(0x0a9580, 0x400)  // dc-bracket forced, ret 0xc=p4
OD_ADDRESS(0x5166f0, 0x360)
DC_LOC(317, 56)
void advManager::DoEventShipyard(NewmapCell* cell, type_point point, bool human_player)
{
    MobilizeCurrHero(0, false, true);

    if (!gpGame->OnSameTeam(cell->shipyard_info.owner, giCurPlayer))
        gpGame->ClaimShipyard(point, giCurPlayer);

    if (!human_player)
        return;

    type_point boat_point(
        cell->shipyard_info.boatX,
        cell->shipyard_info.boatY,
        static_cast<short>(point.z));

    if (boat_point.x == ShipyardInfo::NO_BOAT) {
        if (!gpGame->GetCurrHero()) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_ABANDONED_SHIPYARD],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            NormalDialog(
                format_string(
                    (*GameText)[GENERAL_TEXT_SHIPYARD_BLOCKED_FORMAT],
                    gpGame->GetCurrHero()->name).c_str(),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
    } else {
        NewmapCell* boatCell = gpGame->get_cell(boat_point);

        if (!boatCell->is_trigger
            || (boatCell->type != BOAT && boatCell->type != HERO
                && gpGame->GetBoatsBuilt() < MAX_BUILT_BOATS)) {
            if (gpGame->player[giCurPlayer].resources[GOLD] >= 1000
                && gpGame->player[giCurPlayer].resources[WOOD] >= 10) {
                DoShipyard(0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_OK
                    && gpGame->CreateBoat(
                           cell->shipyard_info.boatX,
                           cell->shipyard_info.boatY,
                           point.z, giCurPlayer, false, 1) != -1) {
                    gpGame->player[giCurPlayer].resources[GOLD] -= 1000;
                    gpGame->player[giCurPlayer].resources[WOOD] -= 10;
                }
            } else {
                NormalDialog((*GameText)[GENERAL_TEXT_BOAT_PURCHASE_CANNOT_AFFORD],
                             NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                             -1, 0);
            }
        } else {
            NormalDialog((*GameText)[GENERAL_TEXT_BOAT_BUILD_BLOCKED],
                         NORMAL_DIALOG_DEFAULT, 208, 40, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        }
    }
}

VA(0x0049e670, 0x15C)
DC_ADDRESS(0x090658, 0x66)
MAC_ADDRESS(0x0a9980, 0x104)
OD_ADDRESS(0x516b30, 0x11a)
DC_LOC(380, 27)
void advManager::DoEventAnchor(hero* current_hero, bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_IN_BOAT) {
        current_hero->flags &= ~hero::HERO_FLAG_IN_BOAT;
        if (!(current_hero->flags & hero::HERO_FLAG_CHEAT_MOVEMENT)) {
            if (current_hero->IsWieldingArtifact(eArtifactAdmiralsHat)) {
                int oldMaxMovePoints = current_hero->maxMobility;
                int oldMovePoints = current_hero->currMobility;
                current_hero->maxMobility = current_hero->GetMobility(false);
                current_hero->currMobility =
                    oldMovePoints * current_hero->maxMobility / oldMaxMovePoints;
            } else {
                current_hero->currMobility = 0;
            }
            advWindow->UpdateHeroLocator(-1, true, true);
        }

        current_hero->facing = cursorDirection;
        cursorType = HERO;
        cursorBaseFrame = 0;
        cursorSequence = current_hero->GetStandSequence();
        cursorVisible = true;
        FizzleCenter(FIZZLE_SOUND_KILL_FADE);

        int bFoughtBattle;
        CheckAdjacentMon(&bFoughtBattle);
    }
}

DC_ADDRESS(0x0906c0, 0x16)
MAC_ADDRESS(0x0a9a84, 0x2c)
DC_LOC(412, 3)
void advManager::EventSound(NewmapCell* cell)
{
    EventSound(cell->type, cell->extraInfo);
}

// The visit lane is the cell's, not a hero flag word: hero::VisitedArena
// (0x4e53c0) and SetVisitedArena (0x4e53e0) index a per-hero dword by the
// cell's own extra-info dword, which is the idiom the six "once per hero,
// keep the reward" handlers borrow.
// advevent.txt row 0 is the prompt and row 1 the already-fought line -
// the first two rows in the file, because "arena" is the first adventure
// object alphabetically. That is the strongest single check on the
// ordering the ADV_EVENT_TEXT enum rests on.
VA(0x0049e7d0, 0x118)
DC_ADDRESS(0x0906d8, 0x13c)
MAC_ADDRESS(0x0a9ab0, 0x1cc)
OD_ADDRESS(0x516cd0, 0x12e)
DC_LOC(421, 51)
void advManager::DoEventArena(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->VisitedArena(cell)) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ARENA_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    int whichStat = 0;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ARENA],
                     NORMAL_DIALOG_CHOOSE_OPTIONAL, -1, -1,
                     RES_PRIMARY_SKILL_ATTACK, 2, RES_PRIMARY_SKILL_DEFENSE, 2,
                     -1, 0, -1, 0);
        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CHOICE_1:
            whichStat = 0;
            break;
        case DIALOG_RETURN_CHOICE_2:
            whichStat = 1;
            break;
        }
    } else if (current_hero->GetPrimarySkill(ePriSkillAttack)
               > current_hero->GetPrimarySkill(ePriSkillDefense)) {
        whichStat = 1;
    }

    current_hero->AdjustPrimarySkill(whichStat, 2);
    current_hero->SetVisitedArena(cell);
}

// It takes the POINT, not the cell, and re-fetches through GetCell -
// which is what its `push point / call GetCell` opening says and what
// makes it usable from an arm that has already lost the cell pointer.
VA(0x0049e8f0, 0x146)
DC_ADDRESS(0x090814, 0x64)
MAC_ADDRESS(0x0a9c7c, 0xac)
OD_ADDRESS(0x516e50, 0x7c)
DC_LOC(478, 14)
void advManager::GiveArtifact(hero* current_hero, type_point point,
                              bool human_player)
{
    NewmapCell* cell = GetCell(point);

    type_artifact artifact;
    artifact.type = cell->GetArtifactIndex();
    current_hero->GiveArtifact(artifact, 1, true);
    if (!human_player)
        AI_equip_artifacts(current_hero);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    current_hero->CheckLevel();
}

// Dreamcast proves this private helper, its
// short `artifact` local and statement order: line 501 loads the artifact
// inside the human-player block. Mac DoEventArtifact calls it; inlined into
// the free arm.
DC_ADDRESS(0x090878, 0x62)
MAC_ADDRESS(0x0a9d28, 0xa4)
DC_LOC(498, 11)
void advManager::DoEventFreeArtifact(hero* current_hero,
                                     NewmapCell* cell,
                                     type_point point,
                                     bool human_player)
{
    if (human_player) {
        short artifact = cell->GetArtifactIndex();
        NormalDialog(gArtifactEvent[artifact],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_ARTIFACT, artifact, -1, 0, -1, 0, -1, 0);
    }
    GiveArtifact(current_hero, point, human_player);
}

// DC events.cpp:518 reads the artifact guard-count bitfield into int amount;
// Complete uses the canonical MapArtifactInfo 14-bit lane at 17..30 (DC's
// older record has a 15-bit lane).
VA(0x0049ea40, 0x304)
DC_ADDRESS(0x0908dc, 0x1fc)
MAC_ADDRESS(0x0a9dcc, 0x290)
OD_ADDRESS(0x516fa0, 0x1d7)
DC_LOC(516, 46)
void advManager::FightForArtifact(hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player)
{
    TCreatureType monster_type = cell->GetArtifactDefender();
    int amount = cell->artifact_info.guard_qty;
    short artifact = cell->GetArtifactIndex();

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        sprintf(gText, (*GameText)[GENERAL_TEXT_GUARDED_ARTIFACT_PROMPT_FORMAT],
                armyGroup::GetArmySizeName(amount, 2),
                GetArmyName(monster_type, 2),
                GetArmyName(monster_type, 2));
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_FIGHT_DECLINED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    if (!CombatMonsterEvent(current_hero, monster_type, &amount, cell, point,
                            eCreatureNone, 0, 0,
                            eCreatureNone, 0, 0)) {
        current_hero->CheckLevel();
        if (human_player) {
            sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_GUARDED_REWARD_FORMAT],
                    akArtifactTraits[artifact].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifact, -1, 0, -1, 0, -1, 0);
        }
        GiveArtifact(current_hero, point, human_player);
    }
}

VA(0x0049ed50, 0x2E8)
DC_ADDRESS(0x090ad8, 0x180)
MAC_ADDRESS(0x0aa05c, 0x260)
OD_ADDRESS(0x517220, 0x1e7)
DC_LOC(570, 50)
void advManager::PayForArtifact(hero* current_hero, NewmapCell* cell,
                                type_point point, const char* dialog_text,
                                short gold_cost, short resource_cost,
                                bool human_player)
{
    int resource_type = cell->GetArtifactResourceCost();

    if (human_player) {
        char resource_name[50];
        short artifact = cell->GetArtifactIndex();
        if (resource_cost > 0) {
            strcpy(resource_name, gResourceNames[resource_type]);
            resource_name[0] = tolower(resource_name[0]);
            sprintf(gText, dialog_text,
                    akArtifactTraits[artifact].m_name,
                    resource_name);
        } else {
            sprintf(gText, dialog_text,
                    akArtifactTraits[artifact].m_name);
        }
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1,
                     RES_ARTIFACT, artifact, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_DECLINED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    long* resources = gpGame->player[current_hero->playerOwner].resources;
    if (resources[GOLD] >= gold_cost
        && resources[resource_type] >= resource_cost) {
        resources[GOLD] -= gold_cost;
        resources[resource_type] -= resource_cost;
        GiveArtifact(current_hero, point, human_player);
    } else if (human_player) {
        NormalDialog(
            (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_CANNOT_AFFORD],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

// Dreamcast events.cpp:629-641 emits DoArtifactSkillRequirement as a
// separate helper; Mac DoEventArtifact calls it twice; inlined at both
// retail call sites.
// Its success arm calls DoEventFreeArtifact and its refusal names a short
// artifact; retail's skill-success dialogs read gArtifactEvent.
DC_ADDRESS(0x090c58, 0xb8)
MAC_ADDRESS(0x0aa2bc, 0xb0)
DC_LOC(629, 13)
void advManager::DoArtifactSkillRequirement(
    hero* current_hero, NewmapCell* cell, type_point point,
    TSecondarySkill skill, const char* dialog_text, bool human_player)
{
    if (current_hero->SSLevel[skill]) {
        DoEventFreeArtifact(current_hero, cell, point, human_player);
    } else if (human_player) {
        short artifact = cell->GetArtifactIndex();
        sprintf(gText, dialog_text, akArtifactTraits[artifact].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

VA(0x0049f040, 0x23)
DC_ADDRESS(0x090d10, 0x24)
MAC_ADDRESS(0x0aa36c, 0x20)  // decorated identity + event-pool index arithmetic
OD_ADDRESS(0x517580, 0x2f)
DC_LOC(647, 2)
TreasureData* advManager::get_treasure_data(NewmapCell* cell) const
{
    return &map->CustomTreasureList[cell->get_custom_index()];
}

// The customised artifact: the editor record
// may put a message OR a composed guardian roster in front of the pickup.
// The Dreamcast publishes the locals - treasure, the short artifact id, the
// four message strings (first_guard_amount / guards / first_guard / msg,
// declared up front and assigned after) and the guard_list armyGroup. Both
// exits inline advManager::GiveArtifact and end on one CheckLevel. DC
// places treasure on line 657 and artifactId on line 659.
VA(0x0049f070, 0x765)
DC_ADDRESS(0x090d34, 0x3ce)
MAC_ADDRESS(0x0aa38c, 0x590)  // dc-bracket forced, ret 0x10=p5
OD_ADDRESS(0x5175f0, 0x4ef)
DC_LOC(656, 99)
void advManager::DoCustomArtifact(hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player)
{
    TreasureData* treasure = get_treasure_data(cell);
    short artifactId = cell->GetArtifactIndex();

    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        if (human_player) {
            if (treasure->Message.length() > 0) {
                OverrideBottomView(BVTYPE_NONE, -1);
                UpdBottomView(false, true, true);
                NormalDialog(treasure->Message.c_str(), NORMAL_DIALOG_YESNO,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                std::string first_guard_amount;
                std::string guards;
                std::string first_guard;
                std::string msg;
                armyGroup guard_list;
                guard_list.Initialize();
                for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
                    if (treasure->Guardians.armies[i] != eCreatureNone)
                        guard_list.Add(treasure->Guardians.armies[i],
                                       treasure->Guardians.numTroops[i], -1);
                }
                long num_armies = guard_list.GetNumArmies();
                first_guard_amount =
                    armyGroup::GetArmySizeName(guard_list.numTroops[0], 2);
                guards = GetArmyName(guard_list.armies[0], 2);
                first_guard = guards;
                if (num_armies > 1) {
                    first_guard = (*GameText)[GENERAL_TEXT_GENERIC_CREATURE_PLURAL];
                    for (i = 1; i < num_armies; i++) {
                        if (i == num_armies - 1)
                            guards += (*GameText)[GENERAL_TEXT_LIST_AND];
                        else
                            guards += ", ";
                        guards += armyGroup::GetArmySizeName(
                            guard_list.numTroops[i], 2);
                        guards += " ";
                        guards += GetArmyName(guard_list.armies[i], 2);
                    }
                }
                msg = format_string((*GameText)[GENERAL_TEXT_GUARDED_ARTIFACT_PROMPT_FORMAT],
                                    first_guard_amount.c_str(),
                                    guards.c_str(), first_guard.c_str());
                NormalDialog(msg.c_str(), NORMAL_DIALOG_YESNO, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
            }
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (!DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                      &treasure->Guardians, -1, true, false)) {
            current_hero->CheckLevel();
            if (human_player) {
                sprintf(gText,
                        (*AdventureEventText)[ADV_EVENT_TEXT_GUARDED_REWARD_FORMAT],
                        akArtifactTraits[artifactId].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_ARTIFACT, artifactId, -1, 0, -1, 0, -1, 0);
            }
            GiveArtifact(current_hero, point, human_player);
        }
        return;
    }

    if (human_player) {
        if (treasure->Message.length() > 0)
            NormalDialog(treasure->Message.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifactId, -1, 0, -1, 0, -1, 0);
        else
            NormalDialog(gArtifactEvent[artifactId],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifactId, -1, 0, -1, 0, -1, 0);
    }
    GiveArtifact(current_hero, point, human_player);
}

// The Dreamcast signature and helper roster
// identify the source surface. This is the ordinary artifact event
// dispatcher. DoEventFreeArtifact loads its artifact inside the
// human-player block (DC events.cpp:501). GiveArtifact is inlined in the
// free arm and called in the skill arms.
VA(0x0049f7e0, 0x2A4)
DC_ADDRESS(0x091104, 0x1b8)
MAC_ADDRESS(0x0aa91c, 0x260)  // anchor-callee DoCustomArtifact+FightForArtifact, ret 0x10=p5
OD_ADDRESS(0x517c20, 0x1f6)
DC_LOC(760, 62)
void advManager::DoEventArtifact(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    if (cell->IsCustomized()) {
        DoCustomArtifact(current_hero, cell, point, human_player);
        return;
    }
    if (cell->IsDefendedArtifact()) {
        FightForArtifact(current_hero, cell, point, human_player);
        return;
    }

    switch (cell->GetArtifactPrice()) {
    case const_free_artifact:
        DoEventFreeArtifact(current_hero, cell, point, human_player);
        break;
    case const_artifact_requires_wisdom:
        DoArtifactSkillRequirement(
            current_hero, cell, point, eSecSkillWisdom,
            (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_WISDOM_FORMAT],
            human_player);
        break;
    case const_artifact_requires_leadership:
        DoArtifactSkillRequirement(
            current_hero, cell, point, eSecSkillLeadership,
            (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_LEADERSHIP_FORMAT],
            human_player);
        break;
    case const_artifact_costs_2000:
        PayForArtifact(current_hero, cell, point,
                       (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_2000_FORMAT],
                       2000, 0, human_player);
        break;
    case const_artifact_costs_2500:
        PayForArtifact(current_hero, cell, point,
                       (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_2500_FORMAT],
                       2500, 3, human_player);
        break;
    case const_artifact_costs_3000:
        PayForArtifact(current_hero, cell, point,
                       (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_3000_FORMAT],
                       3000, 5, human_player);
        break;
    }
}

void do_monster_join_dialog(hero* inHero, armyGroup* monsters, int leaveGuards);

// DC and Mac
// place show_rewards before add_reward and GiveBlackBoxReward. Restoring
// that ordinary body order is byte-flat. The threshold compares through the
// implicit unsigned conversion (DC cmp/hs, Mac cmplw); the former explicit
// static_cast was a stub-era spelling that made this body one cb heavier
// and kept GiveBlackBoxReward's sixth add_reward from expanding it.
VA(0x004a0b00, 0x112)
DC_ADDRESS(0x0912bc, 0x4a)
MAC_ADDRESS(0x0aab7c, 0x7c)
OD_ADDRESS(0x519020, 0x4d)
DC_LOC(826, 8)
static void show_rewards(std::string& text,
                        std::vector<type_dialog_resource>& rewards,
                        long threshold)
{
    if (rewards.size() >= threshold) {
        extended_dialog(text.c_str(), rewards, -1, -1, 0);
        text = DATA_COMPGEN(0x00691210, adventureRolloverEmptyText, "");
        rewards.clear();
    }
}

// DC events.cpp:838-846: ordinary static add_reward owns
// push_back, the empty-text assignment, and show_rewards(..., 8).
// Retail expands this helper and push_back while retaining insert calls.
// Moving the flush into callers loses the nested inlining context.
// `!text.length()` is byte-flat.
DC_ADDRESS(0x091308, 0x84)
MAC_ADDRESS(0x0aabf8, 0x88)
DC_LOC(838, 10)
static void add_reward(std::string& text, const std::string& alternate,
                      std::vector<type_dialog_resource>& rewards,
                      EGameResource resource, long qualifier)
{
    type_dialog_resource reward;
    reward.resource = resource;
    reward.qualifier = qualifier;
    rewards.push_back(reward);
    if (text.length() == 0)
        text = alternate;
    show_rewards(text, rewards, 8);
}

// DC locals include experience_gained, reward_given, msg, amount,
// join_dialog_needed and new_creatures. Both flag locals have ambiguous
// primitive 0x20 records and exclusively boolean use. A bool reward_given
// removes uchar-to-bool test/setne normalization absent from retail and
// restores its two raw-byte return tails after string cleanup. This supports
// the local type hypothesis.
// Removing throwaway enum-conversion aliases is byte-flat. Four expression
// states reproduce four objects; the direct string assignment below restores
// the native lifetime. Remaining vector/string inline decisions are unresolved.
// 2026-10-09 replay: retail expands the show_rewards nested in the sixth
// add_reward (trace site 104, budget 75 against cost 77). A root cb of
// 2381..2440 (now 2350) flips exactly that site; more also expands earlier
// show_rewards and the erase at site 362.
// One function-scope int i counts every loop: retail homes the secondary
// skill and creature counters in the same frame slot (-0x24), and DC keeps
// the primary and secondary counters in one register (r13). Separate loop
// counters put them in two slots (95.63 -> 95.65%). Retail's frame is 12
// bytes larger (0xc0): its loop-body format_string temporaries and later
// reward records take their own slots. A bool skillGiven is flat; declaring
// the artifact with the other locals gives 95.02%.
// The spell arm's rewards.size() > 0 keeps retail's sar/je (!= 0 folds to a
// test mask), and MAKELONG(type, amount) packs the RES_MONSTER qualifier that
// the dialog decodes with HIWORD/LOWORD: 95.65 -> 97.79%. Primary, morale and
// luck apply their bonus before setting reward_given, as DC 881/882, 964/965
// and 986/987 do (byte-flat). DC reads skillLevel bytes directly at 889/896
// and 1041 although hero::get_secondary_skill exists out of line (ai_player)
// and this body keeps every other header inline (is_in_spellbook, size,
// c_str, Dismiss) as a call, so the skill tests index SSLevel. With
// show_rewards' implicit threshold conversion, retail's sixth add_reward now
// expands its show_rewards: 97.79 -> 99.37%. The post-spell show_rewards
// then still expanded erase (budget 69 against cost 69); a root cb of
// 2332..2336 (then 2344) keeps the call. Dreamcast's scope depths supply
// it: a guarded statement sits one level below its test when unbraced and
// two when braced. The reward calls at lines 868, 880, 913, 941, 1002,
// 1006 and 1024 are unbraced and the join dialog at 1098 is braced; each
// brace pair is two cb units, so the root landed on 2332 and the body was
// exact while type_dialog_resource::qualifier was unsigned long. With the
// member Dreamcast's long, add_reward loses its conversion, the root measures
// 2331 and the window moves below it: the post-spell erase expands again
// (99.52%). An unbraced join dialog (root 2329) is exact; braces at the
// experience reward, the experience grant or the locator update, bool
// skillGiven, an if (skillGiven) block, function-scope amount or
// skill/level, for (int i ...), the creature test before the amount read,
// and seven add_reward spellings (empty(), size(), aggregate init, assign,
// a braced arm, an unsigned cast, qualifier first) are not.
// Flat probes at the earlier state: function-wide
// for (int i ...), split or function-scope skill/level, function-scope
// amount, operator[] or GetText at every text, DC's mana reload and per-arm
// amount, bool skillGiven, DC's if (skillGiven) block, true literals; a
// cached skill level gives 95.22%, !rewards.empty() 97.09%.
// The SoD 3.1 /Od body (0x517f30) declares i first, converts the bonus
// before calling GetExperienceBonusFactor, guards the skill reward with
// `if (skillGiven)` and keeps the creature quantity in its own local; all
// four are cost-neutral here. Its mana arm re-reads ManaBonus in each test
// and assigns amount per arm: that body is /Od-exact but its root cost is
// 2336 unbraced (2338 braced) against retail's 2327..2330 (99.52%).
// FLAGGED FOR CLEANUP (accepted for 100%): the join dialog's arm is unbraced against Dreamcast's scope depth at line 1098, for the inline budget;
// with it braced 99.52%. The /Od mana arm is 99.52% too; Complete's body is
// lighter than SoD's statements by 8..11 tuples somewhere.
VA(0x0049fa90, 0x106B)
DC_ADDRESS(0x09138c, 0x870)
MAC_ADDRESS(0x0aac80, 0xab0)  // dc-bracket forced, ret 0x18=p7 + format_string reward text
DC_LOC(852, 255)
bool advManager::GiveBlackBoxReward(const char* text, hero* current_hero,
    NewmapCell* cell, type_point point, bool human_player,
    BlackBoxData* BlackBox)
{
    int i;
    long experience_gained = 0;
    bool reward_given = false;
    std::string msg(text);
    std::string alternate;
    std::vector<type_dialog_resource> rewards;
    alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_REWARD_FORMAT],
                              current_hero->name);

    if (BlackBox->ExperienceBonus > 0) {
        experience_gained = BlackBox->ExperienceBonus
              * current_hero->GetExperienceBonusFactor();
        if (human_player)
            add_reward(msg, alternate, rewards, RES_EXPERIENCE, experience_gained);
        reward_given = true;
    }

    for (i = 0; i < kNumPrimarySkills; i++) {
        if (BlackBox->PrimarySkillBonus[i] > 0) {
            if (human_player)
                add_reward(msg, alternate, rewards,
                          EGameResource(RES_PRIMARY_SKILL_ATTACK + i),
                           BlackBox->PrimarySkillBonus[i]);
            current_hero->AdjustPrimarySkill(i, BlackBox->PrimarySkillBonus[i]);
            reward_given = true;
        }
    }

    for (i = 0; i < BlackBox->SecondarySkills.size(); i++) {
        TSecondarySkill skill = BlackBox->SecondarySkills[i].type;
        TSkillMastery level = BlackBox->SecondarySkills[i].level;
        bool skillGiven = false;
        // hero::get_secondary_skill for these level reads measures 97.48.
        if (current_hero->SSLevel[skill] == 0
            && current_hero->numSSs < kNumSecSkillsPerHero) {
            current_hero->GiveSS(skill, level);
            skillGiven = true;
        } else if (current_hero->SSLevel[skill] > 0
                   && current_hero->SSLevel[skill] < level) {
            current_hero->GiveSS(skill,
                level - current_hero->SSLevel[skill]);
            skillGiven = true;
        }
        if (skillGiven) {
            if (human_player)
                add_reward(msg, alternate, rewards, RES_SECONDARY_SKILL,
                           skill * 3 + level + 2);
            reward_given = true;
        }
    }

    long amount = BlackBox->ManaBonus;
    if (amount != 0) {
        if (current_hero->mana + amount > 999) {
            amount = 999 - current_hero->mana;
        } else if (current_hero->mana + amount < 0) {
            amount = -current_hero->mana;
            alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LOSE_MANA_FORMAT],
                                      current_hero->name);
        } else {
            alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_MANA_FORMAT],
                                      current_hero->name);
        }
        if (human_player && amount != 0)
            add_reward(msg, alternate, rewards, RES_MANA, amount);
        current_hero->mana += amount;
        reward_given = true;
    }

    if (BlackBox->MoraleBonus != 0) {
        if (human_player) {
            if (BlackBox->MoraleBonus < 0) {
                add_reward(msg, format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LOSE_MORALE_FORMAT],
                    current_hero->name), rewards, RES_BAD_MORALE,
                           BlackBox->MoraleBonus);
            } else {
                add_reward(msg, format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_MORALE_FORMAT],
                    current_hero->name), rewards, RES_GOOD_MORALE,
                           BlackBox->MoraleBonus);
            }
        }
        current_hero->moraleBonus += BlackBox->MoraleBonus;
        reward_given = true;
    }

    if (BlackBox->LuckBonus != 0) {
        if (human_player) {
            if (BlackBox->LuckBonus < 0) {
                add_reward(msg, format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LOSE_LUCK_FORMAT],
                    current_hero->name), rewards, RES_BAD_LUCK,
                           BlackBox->LuckBonus);
            } else {
                add_reward(msg, format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_LUCK_FORMAT],
                    current_hero->name), rewards, RES_GOOD_LUCK,
                           BlackBox->LuckBonus);
            }
        }
        current_hero->luckBonus += BlackBox->LuckBonus;
        reward_given = true;
    }
    show_rewards(msg, rewards, 1);

    for (i = 0; i < NUM_RESOURCES; i++) {
        if (BlackBox->ResQty[i] != 0) {
            if (human_player) {
                if (BlackBox->ResQty[i] > 0)
                    add_reward(msg, format_string(
                        (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_TREASURE_FORMAT],
                        current_hero->name), rewards, EGameResource(i),
                               BlackBox->ResQty[i]);
                else
                    add_reward(msg, format_string(
                        (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LOSE_TREASURE_FORMAT],
                        current_hero->name), rewards, EGameResource(i),
                               BlackBox->ResQty[i] - 100000);
            }
            current_hero->GiveResource(i, BlackBox->ResQty[i]);
            reward_given = true;
        }
    }
    show_rewards(msg, rewards, 1);

    type_artifact artifact(eArtifactNone);
    for (i = 0; i < BlackBox->Artifacts.size(); i++) {
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            if (human_player)
                add_reward(msg, format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_TREASURE_FORMAT],
                    current_hero->name), rewards, RES_ARTIFACT,
                           BlackBox->Artifacts[i]);
            artifact.type = BlackBox->Artifacts[i];
            current_hero->GiveArtifact(artifact, 1, true);
            if (!human_player)
                AI_equip_artifacts(current_hero);
            reward_given = true;
        }
    }
    show_rewards(msg, rewards, 1);

    if (current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        for (i = 0; i < BlackBox->Spells.size(); i++) {
            if (akSpellTraits[BlackBox->Spells[i]].m_level
                    <= current_hero->SSLevel[eSecSkillWisdom] + 2
                && !current_hero->is_in_spellbook(BlackBox->Spells[i])) {
                if (human_player) {
                    // Mac 0xab3c8..0xab3e8 assigns the returned string
                    // directly. A named copy adds a CodeWarrior copy ctor
                    // and destructor absent from native; preserve this
                    // lifetime despite Windows 96.35 -> 95.28%.
                    if (rewards.size() > 0) {
                        msg = format_string(
                            (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELLS_FORMAT],
                            current_hero->name);
                    }
                    add_reward(msg, format_string(
                        (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELL_FORMAT],
                        current_hero->name), rewards, RES_SPELL,
                               BlackBox->Spells[i]);
                }
                current_hero->AddSpell(BlackBox->Spells[i]);
                reward_given = true;
            }
        }
    }
    show_rewards(msg, rewards, 1);

    bool join_dialog_needed = false;
    armyGroup new_creatures = BlackBox->Creatures;
    // The retail loop-back uses signed jl; an unsigned index emits jb.
    // DC events.cpp:1062 (0x91a02..0x91a08) stores the creature quantity
    // into the procedure-local long amount used for mana; the SoD 3.1 /Od
    // body (0x517f30) gives it its own slot after type, as here.
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        // Read the native creature enum view and pass it directly to the
        // typed AI boundary; legacy Add/GetArmyName accept its int value.
        TCreatureType type = new_creatures.armies[i];
        long quantity = new_creatures.numTroops[i];
        if (type == eCreatureNone)
            continue;
        if (human_player) {
            if (quantity == 1)
                alternate = format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_CREATURE_JOINS_FORMAT],
                    GetArmyName(type, 1), current_hero->name);
            else
                alternate = format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_CREATURES_JOIN_FORMAT],
                    GetArmyName(type, 2), current_hero->name);
            add_reward(msg, alternate, rewards, RES_MONSTER,
                       MAKELONG(type, quantity));
        }
        if (current_hero->heroArmy.Add(type, quantity, -1)) {
            new_creatures.Dismiss(i);
        } else if (human_player) {
            join_dialog_needed = true;
        } else {
            AI_join_decision(current_hero, type, quantity);
        }
        reward_given = true;
    }

    if (human_player) {
        if (msg.length() > 0)
            extended_dialog(msg.c_str(), rewards, -1, -1, 0);
    }
    if (join_dialog_needed)
        do_monster_join_dialog(current_hero, &new_creatures, 0);
    if (experience_gained > 0)
        current_hero->GiveExperience(experience_gained, 1, true);
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(true, true, true);
    return reward_given;
}

VA_COMPGEN(0x0054c120, 0x43, VECTOR_CLEAR, type_dialog_resource)

VA_COMPGEN(0x005b8cc0, 0x0f, STD_CONSTRUCT, type_dialog_resource)

VA(0x004a0c20, 0x23)
DC_ADDRESS(0x091bfc, 0x1c)
MAC_ADDRESS(0x0ab730, 0x1c)  // decorated identity + event-pool index arithmetic
OD_ADDRESS(0x5190f0, 0x2f)
DC_LOC(1114, 2)
BlackBoxData* advManager::get_black_box(const ExtraInfoUnion* cell) const
{
    return &map->BlackBoxList[cell->black_box_info.index];
}

// The BlackBox pointer is HOMED on the frame because the guardians test
// walks a working copy of it forward to the armyGroup at +0x14 and the
// reward call needs the original back.
VA(0x004a0c50, 0x277)
DC_ADDRESS(0x091c18, 0x1a0)
MAC_ADDRESS(0x0ab74c, 0x268)
OD_ADDRESS(0x519130, 0x1ca)
DC_LOC(1123, 40)
void advManager::DoEventBlackBox(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    BlackBoxData* BlackBox = cell->get_black_box();

    if (human_player) {
        if (strlen(BlackBox->Message.c_str()) > 0)
            NormalDialog(BlackBox->Message.c_str(), NORMAL_DIALOG_DEFAULT,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    if (BlackBox->HasCustomGuardians && BlackBox->Guardians.GetNumArmies()) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GUARDED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &BlackBox->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
    }

    if (!GiveBlackBoxReward("", current_hero, cell, point,
                            human_player, BlackBox)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_NOTHING],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a0ed0, 0x13D)
DC_ADDRESS(0x091db8, 0x18c)
MAC_ADDRESS(0x0ab9b4, 0x1f0)
OD_ADDRESS(0x519370, 0x1a8)
DC_LOC(1170, 44)
void advManager::HandleMapEvent(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    BlackBoxData* BlackBox = &map->BlackBoxList[cell->extraInfo & 0x3ff];
    const char* text = BlackBox->Message.c_str();

    if (BlackBox->HasCustomGuardians && BlackBox->Guardians.GetNumArmies()) {
        if (human_player) {
            if (!*text) {
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GUARDED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                NormalDialog(text, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                             -1, 0, -1, 0);
                text = "";
            }
        }
        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &BlackBox->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
    }

    GiveBlackBoxReward(text, current_hero, cell, point, human_player,
                       BlackBox);

    if (cell->event_info.cancel_after_visit) {
        cell->extraInfo = 0;
        cell->type = NOTHING;
        cell->is_trigger = 0;
    }
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(0);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);
}

// The movement rewrite is skipped for a hero under the unlimited-movement
// cheat (HERO_FLAG_CHEAT_MOVEMENT); otherwise it PRESERVES THE FRACTION:
// the new allowance is GetMobility(1) and the remainder is scaled by the
// old ratio with a signed `imul`/`cdq`/`idiv`. Without the Admiral's Hat
// (artifact 0x88) the remainder is simply zeroed - boarding costs the rest
// of the turn.
VA(0x004a1010, 0x10D)
DC_ADDRESS(0x091f44, 0xa6)
MAC_ADDRESS(0x0abba4, 0x148)
OD_ADDRESS(0x519590, 0x17a)
DC_LOC(1219, 41)
void advManager::DoEventBoat(hero* current_hero, NewmapCell* cell)
{
    boat* heroBoat = &gpGame->boatPool[cell->extraInfo];

    heroBoat->restore_cell();
    current_hero->flags |= hero::HERO_FLAG_IN_BOAT;
    current_hero->flightLevel = eMasteryInvalid;
    current_hero->waterWalkLevel = eMasteryInvalid;
    if (!(current_hero->flags & hero::HERO_FLAG_CHEAT_MOVEMENT)) {
        if (current_hero->IsWieldingArtifact(eArtifactAdmiralsHat)) {
            int oldMaxMovePoints = current_hero->maxMobility;
            int oldMovePoints = current_hero->currMobility;
            current_hero->maxMobility = current_hero->GetMobility(true);
            current_hero->currMobility =
                oldMovePoints * current_hero->maxMobility / oldMaxMovePoints;
        } else {
            current_hero->currMobility = 0;
        }
        advWindow->UpdateHeroLocator(-1, true, true);
    }

    heroBoat->occupying_hero = current_hero->id;
    heroBoat->occupied = 1;
    heroBoat->playerOwner = current_hero->playerOwner;
    if (gpGame->IsLocalHuman(heroBoat->playerOwner)) {
        cursorType = BOAT;
        cursorDirection = heroBoat->facing;
        cursorBaseFrame = 0;
        cursorSequence = heroBoat->GetStandSequence();
        cursorVisible = true;
        CompleteDraw(false);
        UpdateScreen(0, 0);
    }
}

// Dreamcast keeps these object visitors as named source boundaries; Mac
// retains their bodies, and retail inlines them in DispatchEvent.
DC_ADDRESS(0x091fec, 0xf4)
MAC_ADDRESS(0x0abcec, 0x138)
DC_LOC(1266, 16)
void advManager::DoEventBorderGuard(type_point point, NewmapCell* cell,
                                    bool human_player)
{
    if (gpGame->GuardFlags[cell->objectIndex] & giCurPlayerBit) {
        if (human_player) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_BORDER_GUARD_PROMPT],
                NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        }
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    } else if (human_player) {
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_BORDER_GUARD_DENIED],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

// Mac's separate border-gate visitor, called by DispatchEvent; this body
// does not use point. The earlier Dreamcast build has no named body.
MAC_ADDRESS(0x0abe24, 0x9c)
void advManager::doEventBorderGate(type_point, NewmapCell* cell,
                                   bool humanPlayer)
{
    if (!(gpGame->GuardFlags[cell->objectIndex]
          & giCurPlayerBit)) {
        if (humanPlayer)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_BORDER_GUARD_DENIED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

DC_ADDRESS(0x0920e0, 0xa6)
MAC_ADDRESS(0x0abec0, 0x130)
DC_LOC(1287, 13)
void advManager::DoEventBorderTent(NewmapCell* cell,
                                   bool human_player)
{
    if (gpGame->GuardFlags[cell->objectIndex]
        & giCurPlayerBit) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_BORDER_TENT_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_BORDER_TENT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        gpGame->GuardFlags[cell->objectIndex] |= giCurPlayerBit;
    }
}

DC_ADDRESS(0x092188, 0x96)
MAC_ADDRESS(0x0abff0, 0x1f0)
DC_LOC(1305, 18)
void advManager::DoEventBouy(hero* current_hero, NewmapCell* cell,
                             bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_BUOY) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_BUOY_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        current_hero->flags |= hero::HERO_FLAG_VISITED_BUOY;
        current_hero->moraleBonus += 1;
        gpGame->SetInfoFlag(BuoyInfo, giCurPlayer);
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_BUOY],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    }
}

DC_ADDRESS(0x092220, 0xc8)
MAC_ADDRESS(0x0ac1e0, 0x1fc)
DC_LOC(1330, 19)
void advManager::DoEventCloverField(hero* current_hero,
                                    NewmapCell* cell,
                                    bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_CLOVER_FIELD_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        current_hero->flags |= hero::HERO_FLAG_VISITED_CLOVER_FIELD;
        gpGame->SetInfoFlag(CloverFieldInfo, giCurPlayer);
        current_hero->luckBonus += 2;
        current_hero->currMobility = 0;
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_CLOVER_FIELD],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
    }
}

// EraseAndFizzle is inlined here, as in monsters_fight, and FizzleCenter
// inside it.

// DC 1361 gives the dialog one unbraced if-body; only the closing
// SetEnvironmentOrigin is braced (DC 1369).
VA(0x004a1120, 0x1C4)
DC_ADDRESS(0x0922e8, 0xc6)
MAC_ADDRESS(0x0ac3dc, 0x124)
OD_ADDRESS(0x519cf0, 0xc9)
DC_LOC(1355, 17)
void advManager::DoEventCampfire(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    int qty = cell->GetCampfireSize();
    int resource = cell->GetCampfireResource();

    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_CAMPFIRE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, qty * 100,
                     resource, qty, -1, 0, -1, 0);
    current_hero->GiveResource(GOLD, qty * 100);
    current_hero->GiveResource(resource, qty);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    if (human_player) {
        SetEnvironmentOrigin(current_hero->get_location(), 1);
    }
}

VA(0x004a12f0, 0x1B3)
DC_ADDRESS(0x0923b0, 0x190)
MAC_ADDRESS(0x0ac500, 0x324)
OD_ADDRESS(0x519e50, 0x210)
DC_LOC(1378, 46)
void advManager::DoEventIdol(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if ((current_hero->flags & hero::HERO_FLAG_IDOL_LUCK)
        || (current_hero->flags & hero::HERO_FLAG_IDOL_MORALE)) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_IDOL_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (gpGame->day == DAY_OF_WEEK_SUNDAY) {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_IDOL],
                             NORMAL_DIALOG_DEFAULT, -1, -1, RES_GOOD_LUCK, 0,
                             RES_GOOD_MORALE, 0, -1, 0, -1, 0);
            current_hero->luckBonus++;
            current_hero->moraleBonus++;
            current_hero->flags |= hero::HERO_FLAG_IDOL_LUCK;
            current_hero->flags |= hero::HERO_FLAG_IDOL_MORALE;
        } else if (gpGame->day & 1) {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_IDOL],
                             NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
            current_hero->luckBonus++;
            current_hero->flags |= hero::HERO_FLAG_IDOL_LUCK;
        } else {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_IDOL],
                             NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
            current_hero->moraleBonus++;
            current_hero->flags |= hero::HERO_FLAG_IDOL_MORALE;
        }
        gpGame->SetInfoFlag(IdolOfFortuneInfo, giCurPlayer);
    }
}

VA(0x004a14b0, 0xEC)
DC_ADDRESS(0x092540, 0xba)
MAC_ADDRESS(0x0ac824, 0x154)
OD_ADDRESS(0x51a0f0, 0xe2)
DC_LOC(1430, 20)
void advManager::DoEventCoverOfDarkness(NewmapCell* cell, type_point point,
                                        bool human_player)
{
    if (human_player) {
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_COVER_OF_DARKNESS],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    if (gbRemoteOn) {
        CResetVisibilityMsg msg(point, giCurPlayer, 20);
        TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
    }
    gpGame->ResetVisibility(point.x, point.y, point.z, giCurPlayer, 20);
    gpGame->ResetAllPlayerVisibility();
    CompleteDraw(false);
    UpdateScreen(0, 0);
}

VA(0x004a15a0, 0x301)
DC_ADDRESS(0x0925fc, 0x218)
MAC_ADDRESS(0x0ac978, 0x274)
OD_ADDRESS(0x51a270, 0x262)
DC_LOC(1456, 41)
void advManager::DoEventCreatureBank(hero* current_hero, NewmapCell* cell,
                                     type_point point, bool human_player)
{
    std::string name = const_creature_bank_traits[cell->objectIndex].m_name;
    std::string dialog_text;

    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->creature_bank_info.empty) {
        if (human_player) {
            dialog_text = format_string((*AdventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_EMPTY_FORMAT],
                                        name.c_str());
            NormalDialog(dialog_text.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (human_player) {
        dialog_text = format_string((*AdventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_PROMPT_FORMAT],
                                    name.c_str());
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog(dialog_text.c_str(),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    } else {
        short choice = 0;
        if (AI_value_of_event(current_hero, point) <= 0)
            return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

// The creature dwelling (jump-table arms
// 0x11 and 0x14): fight the guards if an enemy owns it, claim it, then
// either sweep the free growth (GeneratorEvent's own loop, with a line
// per outcome) or fall through to the recruit window when a leveled
// dwelling is present. The Dreamcast publishes the locals - the two
// rollover-name tables pick generator_name, the guarded prompt is a
// block-scoped string destroyed before the combat, and the AI tail hands
// an owned-or-unowned dwelling to AI_PurchaseCreatures.
// DC 1558 re-tests the owner after the hostile-owner block, at function
// scope: the friendly branch of 1523 jumps straight to it, so the claim
// test runs on both paths.
VA(0x004a18b0, 0x79A)
DC_ADDRESS(0x092814, 0x52a)
MAC_ADDRESS(0x0acbec, 0x7c8)  // dc-bracket forced, ret 0x10=p5
DC_LOC(1505, 138)
void advManager::DoEventCreatureGenerator(hero* current_hero, NewmapCell* cell,
                                          type_point point, bool human_player)
{
    TAdventureObjectType generator_count;
    int index;
    int generatorId;
    generator* currentGenerator;
    const char* generator_name;

    generator_count = cell->type;
    index = cell->objectIndex;
    if (cell->type == CREATURE_GENERATOR_1)
        generator_name = gCreatureGenerator1Names[index];
    else
        generator_name = gCreatureGenerator4Names[index];

    generatorId = gpGame->GetGeneratorId(point.x, point.y, point.z);
    currentGenerator = &gpGame->generatorPool[generatorId];

    if (!gpGame->OnSameTeam(currentGenerator->get_owner(), giCurPlayer)) {
        if (currentGenerator->guards.HasCreatures()) {
            if (human_player) {
                std::string prompt;
                TCreatureType guard_type;
                long guard_qty;
                int i;
                for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
                    if (currentGenerator->guards.armies[i] != eCreatureNone)
                        break;
                }
                guard_type = currentGenerator->guards.armies[i];
                guard_qty = currentGenerator->guards.get_creature_total();
                OverrideBottomView(BVTYPE_NONE, -1);
                UpdBottomView(false, true, true);
                prompt = format_string(
                    (*GameText)[GENERAL_TEXT_GUARDED_OBJECT_PROMPT_FORMAT], generator_name,
                    armyGroup::GetArmySizeName(guard_qty, 2),
                    GetArmyName(guard_type, 2));
                NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO, -1, -1, -1, 0,
                             -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                    return;
            } else if (AI_value_of_event(current_hero, point) <= 0) {
                return;
            }
            if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                         &currentGenerator->guards, -1, true, false))
                return;
        }
    }
    if (!gpGame->OnSameTeam(currentGenerator->get_owner(),
                            giCurPlayer))
        gpGame->ClaimGenerator(generatorId, giCurPlayer);

    if (human_player) {
        switch (generator_count) {
        case CREATURE_GENERATOR_1:
            sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_ONE_FORMAT],
                    generator_name,
                    GetArmyName(currentGenerator->type[0], 2));
            break;
        case CREATURE_GENERATOR_4:
            sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_MULTIPLE_FORMAT],
                    generator_name,
                    GetArmyName(currentGenerator->type[0], 2),
                    GetArmyName(currentGenerator->type[1], 2),
                    GetArmyName(currentGenerator->type[2], 2),
                    GetArmyName(currentGenerator->type[3], 2));
            break;
        }
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    }

    if (human_player) {
        if (currentGenerator->get_owner() == giCurPlayer) {
            bool canRecruit = false;
            int i;
            std::string result;
            for (i = 0; i < 4; i++) {
                TCreatureType creature = currentGenerator->type[i];
                if (creature == eCreatureNone)
                    continue;

                if (akCreatureTypeTraits[creature].level != 0) {
                    canRecruit = true;
                    continue;
                }

                if (currentGenerator->population[i] == 0) {
                    result += format_string((*GameText)[GENERAL_TEXT_NO_CREATURES_TO_RECRUIT_FORMAT],
                        akCreatureTypeTraits[creature].m_plural_name);
                    continue;
                }

                if (!current_hero->heroArmy.Add(
                        creature, currentGenerator->population[i], -1)) {
                    result += format_string((*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                        GetArmyName(creature,
                                    currentGenerator->population[i]));
                    continue;
                }

                result += format_string((*GameText)[GENERAL_TEXT_CREATURES_JOIN_FORMAT],
                    currentGenerator->population[i],
                    GetArmyName(creature,
                                currentGenerator->population[i]));
                currentGenerator->population[i] = 0;
            }

            if (result.length() > 0)
                NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
            if (!canRecruit)
                return;
        }
        GeneratorEvent(current_hero, cell, point);
    } else {
        if (currentGenerator->get_owner() == giCurPlayer
            || currentGenerator->get_owner() < 0)
            AI_PurchaseCreatures(current_hero, currentGenerator);
    }
}

// DC1653/1661 call TTextResource::operator[], as do Garden (1858/1866),
// MercenaryCamp (2303/2311) and PowerSchool (2492/2500).
VA(0x004a2050, 0xE4)
DC_ADDRESS(0x092d40, 0xac)
MAC_ADDRESS(0x0ad3b4, 0x224)
OD_ADDRESS(0x51adc0, 0xda)
DC_LOC(1649, 19)
void advManager::DoEventDefenseTower(hero* current_hero, NewmapCell* cell,
                                     bool human_player)
{
    if (current_hero->DefenseTowerFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_DEFENSE_TOWER_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player) {
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_DEFENSE_TOWER],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_DEFENSE, 1, -1, 0, -1, 0, -1, 0);
        }
        current_hero->AdjustPrimarySkill(ePriSkillDefense, 1);
        gpGame->SetInfoFlag(DefenseTowerInfo, giCurPlayer);
        current_hero->DefenseTowerFlags |= 1 << cell->extraInfo;
    }
}

// DC events.cpp:1677 isolates the creature-bank empty bit; the canonical
// bank record reads it.
VA(0x004a2140, 0xE8)
DC_ADDRESS(0x092dec, 0x11a)
MAC_ADDRESS(0x0ad5d8, 0x18c)
OD_ADDRESS(0x51aed0, 0x10e)
DC_LOC(1675, 26)
void advManager::do_event_dragon_city(hero* current_hero, NewmapCell* cell,
                                   type_point point, bool human_player)
{
    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->creature_bank_info.empty && human_player) {
        NormalDialog((*GameText)[GENERAL_TEXT_DRAGON_CITY_EMPTIED],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        return;
    }

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_DRAGON_CITY_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }
    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

DC_ADDRESS(0x092f08, 0x9e)
MAC_ADDRESS(0x0ad764, 0x200)
DC_LOC(1707, 18)
void advManager::DoEventFaerieRing(hero* current_hero,
                                   NewmapCell* cell,
                                   bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_FAERIE_RING_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_FAERIE_RING],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_FAERIE_RING;
        gpGame->SetInfoFlag(FaerieRingInfo, giCurPlayer);
        current_hero->luckBonus += 1;
    }
}

VA(0x004a2230, 0x250)
DC_ADDRESS(0x092fa8, 0x184)
MAC_ADDRESS(0x0ad964, 0x234)
OD_ADDRESS(0x51b140, 0x189)
DC_LOC(1731, 32)
void advManager::DoEventFlotsam(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    switch (cell->extraInfo) {
    case FLOTSAM_NOTHING:
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_FLOTSAM_NOTHING],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case FLOTSAM_WOOD:
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_FLOTSAM_WOOD],
                         NORMAL_DIALOG_DEFAULT, -1, -1, WOOD, 5, -1, 0, -1, 0,
                         -1, 0);
        current_hero->GiveResource(WOOD, 5);
        break;
    case FLOTSAM_WOOD_AND_GOLD:
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_FLOTSAM_WOOD_AND_GOLD],
                NORMAL_DIALOG_DEFAULT, -1, -1, WOOD, 5, GOLD, 200, -1, 0, -1,
                0);
        current_hero->GiveResource(WOOD, 5);
        current_hero->GiveResource(GOLD, 200);
        break;
    case FLOTSAM_LARGE:
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_FLOTSAM_LARGE],
                         NORMAL_DIALOG_DEFAULT, -1, -1, WOOD, 10, GOLD, 500,
                         -1, 0, -1, 0);
        current_hero->GiveResource(WOOD, 10);
        current_hero->GiveResource(GOLD, 500);
        break;
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a2480, 0x16C)
DC_ADDRESS(0x09312c, 0x16a)
MAC_ADDRESS(0x0adb98, 0x318)
OD_ADDRESS(0x51b330, 0x1f2)
DC_LOC(1769, 47)
void advManager::DoEventFountain(hero* current_hero, NewmapCell* cell,
                                 bool human_player)
{
    cell->SetCellVisited(current_hero->playerOwner);
    if ((current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
        || (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1)
        || (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2)
        || (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    if (human_player) {
        if (cell->fountain_of_fortune_info.luck_bonus > 0)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_GOOD_LUCK, 0, -1, 0, -1, 0,
                -1, 0);
        else
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_BAD_LUCK, 0, -1, 0, -1, 0,
                -1, 0);
    }

    switch (cell->fountain_of_fortune_info.luck_bonus) {
    case FOUNTAIN_LUCK_CURSED:
        current_hero->flags |= hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1;
        break;
    case FOUNTAIN_LUCK_PLUS_1:
        current_hero->flags |= hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1;
        break;
    case FOUNTAIN_LUCK_PLUS_2:
        current_hero->flags |= hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2;
        break;
    case FOUNTAIN_LUCK_PLUS_3:
        current_hero->flags |= hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3;
        break;
    }

    gpGame->SetInfoFlag(FountainOfFortuneInfo, giCurPlayer);
    current_hero->luckBonus += cell->fountain_of_fortune_info.luck_bonus;
}

VA(0x004a25f0, 0x113)
DC_ADDRESS(0x093298, 0xce)
MAC_ADDRESS(0x0adeb0, 0x24c)
OD_ADDRESS(0x51b5a0, 0x11b)
DC_LOC(1822, 25)
void advManager::DoEventFountainOfYouth(hero* current_hero, NewmapCell* cell,
                                        bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_YOUTH_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_YOUTH],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    gpGame->SetInfoFlag(FountainOfYouthInfo, giCurPlayer);
    current_hero->flags |= hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH;
    current_hero->moraleBonus++;
    current_hero->maxMobility += 400;
    current_hero->currMobility += 400;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

VA(0x004a2710, 0xE4)
DC_ADDRESS(0x093368, 0xfc)
MAC_ADDRESS(0x0ae0fc, 0x224)
OD_ADDRESS(0x51b710, 0xda)
DC_LOC(1854, 21)
void advManager::DoEventGarden(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    if (current_hero->GardenOfRevelationFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_GARDEN_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    } else {
        if (human_player) {
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_GARDEN],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_KNOWLEDGE, 1, -1, 0, -1, 0, -1, 0);
        }
        current_hero->AdjustPrimarySkill(ePriSkillKnowledge, 1);
        gpGame->SetInfoFlag(GardenOfRevelationInfo, giCurPlayer);
        current_hero->GardenOfRevelationFlags |= 1 << cell->extraInfo;
    }
}

VA(0x004b0000, 0x8A)  // retained comparator
DC_ADDRESS(0x09cdc0, 0x48)
OD_ADDRESS(0x52b750, 0xa5)
DC_LOC(1883, 7)
inline bool spell_level_order::operator()(SpellID first,
                                          SpellID second) const
{
    if (akSpellTraits[first].m_level == akSpellTraits[second].m_level)
        return strcmp(akSpellTraits[first].m_name,
                      akSpellTraits[second].m_name) < 0;
    return akSpellTraits[first].m_level > akSpellTraits[second].m_level;
}

// The two events.obj/philai.obj helpers this handler needs. 0x4a2940 is
// exchange_spells (dc 0x93464), the ONE events.obj row the Dreamcast
// xref graph gives do_event_hero as a bsr call, and retail reaches it as
// a /Gr fastcall with the two heroes in ecx and edx. 0x525dc0 is
// AI_friendly_hero_meeting (philai.obj, dc 0x10e678) - do_event_hero's
// only philai callee, taking the same pair in the same registers, and it
// is the AI's alternative to the human's HeroSwap on the very same
// branch.
static void exchange_spells(hero* first_hero, hero* second_hero);
void AI_friendly_hero_meeting(hero* current_hero, hero* otherHero);

// game::GetHero is inlined at the top - its `-1` arm gives the null hero
// the cell can carry - and so is game::OnSameTeam.

// The town test passes the point's three coordinates separately to
// GetTownId.
VA(0x004a2800, 0x13F)
DC_ADDRESS(0x0939bc, 0x15a)
MAC_ADDRESS(0x0aeab8, 0x1c0)
OD_ADDRESS(0x51b820, 0x167)
DC_LOC(2029, 34)
void advManager::do_event_hero(hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player)
{
    DemobilizeCurrHero(false, true);

    hero* target_hero = gpGame->GetHero(cell->extraInfo);
    if (human_player || target_hero->belongs_to_human()) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
    }

    if (gpGame->OnSameTeam(target_hero->playerOwner, giCurPlayer)) {
        exchange_spells(current_hero, target_hero);
        if (human_player)
            HeroSwap(current_hero, target_hero);
        else
            AI_friendly_hero_meeting(current_hero, target_hero);
        return;
    }

    int townId = gpGame->GetTownId(point.x, point.y, point.z);
    if (townId >= 0) {
        TownEvent(cell, point, human_player);
        return;
    }

    DoCombat(point, current_hero, &current_hero->heroArmy, target_hero->playerOwner, NULL,
             target_hero, &target_hero->heroArmy, -1, true, false);
}

// Allied heroes exchange every spell the other
// can learn through Scholar. Dreamcast supplies the original helper, local
// inventory and scope order; retail proves the Complete limits, dialog rows
// and asymmetric seven-icon packing policy. Both builds put the two transfer
// directions under an exclusive spell-ownership if/else and reload the first
// hero's Scholar level for the dialog icon after swapping heroes.
// The Chinese SoD 3.1 game appends the "from <hero>" fragment ahead of the
// learned spells' names, as its sentence order needs; English SoD 3.0, 3.1,
// 3.2 and Complete append it after the list (see the version notes).
//
// Evidence: the SoD 3.1 /Od body (0x51b9e0) reads SSLevel directly, calls
// the by-value max for the Scholar level and keeps every local in this
// declaration order: the stored-but-folded `maxIcons` constant, the two icon
// counts initialised after the sorts and one `i` for both loops. With the
// Chinese fragment order it is exact at /Od. DC calls min at lines
// 1913/1915, appends spells with push_back and builds the message with
// operator+= (1979-2019); its local records keep enum SpellID vectors and
// loop variable, and their comparator and sort instantiations take that
// enum. Exact with hero's bool spell tables: retail repeats the first hero's
// ownership test in the else arm (0x4a2a8c) and loads the second hero's
// flag separately in each arm; over byte tables compared `!= 0` VC6 folds
// that test and hoists the load (99.24%). Both builds destroy
// format_string's temporary at expression end; do not extend its lifetime.
VA(0x004a2940, 0x85C)
DC_ADDRESS(0x093464, 0x556)
MAC_ADDRESS(0x0ae320, 0x6dc)  // anchor-callee from do_event_hero + full retail semantics
DC_LOC(1898, 124)
static void exchange_spells(hero* first_hero, hero* second_hero)
{
    const int magic_scholar_level = max(
        first_hero->SSLevel[eSecSkillMagicScholar],
        second_hero->SSLevel[eSecSkillMagicScholar]);
    SpellID spell;
    std::vector<SpellID> spells_learned;
    std::vector<SpellID> spells_taught;

    if (first_hero->SSLevel[eSecSkillMagicScholar]
        < second_hero->SSLevel[eSecSkillMagicScholar])
        std::swap(first_hero, second_hero);

    if (magic_scholar_level > 0
        && first_hero->IsWieldingArtifact(eArtifactSpellbook)
        && second_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        const int firstSpellLevel = min(
            magic_scholar_level + 1,
            first_hero->SSLevel[eSecSkillWisdom] + 2);
        const int secondSpellLevel = min(
            magic_scholar_level + 1,
            second_hero->SSLevel[eSecSkillWisdom] + 2);

        for (spell = eSpellSummonBoat; spell < kNumSpells;
             spell = static_cast<SpellID>(spell + 1)) {
            if (first_hero->is_in_spellbook(spell)) {
                if (!second_hero->is_in_spellbook(spell)
                    && akSpellTraits[spell].m_level <= secondSpellLevel) {
                    second_hero->AddSpell(spell);
                    if (gpCurPlayer->IsLocalHuman())
                        spells_taught.push_back(spell);
                }
            } else if (second_hero->is_in_spellbook(spell)) {
                if (!first_hero->is_in_spellbook(spell)
                    && akSpellTraits[spell].m_level <= firstSpellLevel) {
                    first_hero->AddSpell(spell);
                    if (gpCurPlayer->IsLocalHuman())
                        spells_learned.push_back(spell);
                }
            }
        }
    }

    if (spells_learned.size() + spells_taught.size() == 0)
        return;

    std::string msg;
    std::vector<type_dialog_resource> spells_exchanged;
    type_dialog_resource spell_info;

    msg = format_string((*GameText)[GENERAL_TEXT_SCHOLAR_MAGIC_INTRO_FORMAT], first_hero->name);
    spell_info.resource = RES_SECONDARY_SKILL;
    spell_info.qualifier = eSecSkillMagicScholar * 3
                           + first_hero->SSLevel[eSecSkillMagicScholar] + 2;
    spells_exchanged.push_back(spell_info);

    std::sort(spells_learned.begin(), spells_learned.end(),
              spell_level_order());
    std::sort(spells_taught.begin(), spells_taught.end(),
              spell_level_order());

    const int maxIcons = 7;
    int learnedIconCount = 4;
    int taughtIconCount = 3;
    int i;

    learnedIconCount = max(learnedIconCount, maxIcons - spells_taught.size());
    taughtIconCount = max(taughtIconCount, maxIcons - spells_learned.size());

    if (spells_learned.size() > 0) {
        // Chinese: "from <hero>" leads the learned spells; Complete and the
        // English builds append it after the list.
        msg += format_string((*GameText)[GENERAL_TEXT_FROM_HERO_FORMAT], second_hero->name);
        msg += (*GameText)[GENERAL_TEXT_LEARNS_FRAGMENT];
        for (i = 0; i < spells_learned.size(); i++) {
            if (i < learnedIconCount) {
                spell_info.resource = RES_SPELL;
                spell_info.qualifier = spells_learned[i];
                spells_exchanged.push_back(spell_info);
            }
            if (i > 0) {
                if (i == spells_learned.size() - 1)
                    msg += (*GameText)[GENERAL_TEXT_LIST_AND];
                else
                    msg += DATA_COMPGEN(0x0066032c, listSeparator, ", ");
            }
            msg += akSpellTraits[spells_learned[i]].m_name;
        }
    }

    if (spells_taught.size() > 0) {
        if (spells_learned.size() > 0) {
            msg += DATA_COMPGEN(0x00660db4, commaText, ",");
            msg += (*GameText)[GENERAL_TEXT_LIST_AND];
        }
        msg += (*GameText)[GENERAL_TEXT_TEACHES_FRAGMENT];
        for (i = 0; i < spells_taught.size(); i++) {
            if (i < taughtIconCount) {
                spell_info.resource = RES_SPELL;
                spell_info.qualifier = spells_taught[i];
                spells_exchanged.push_back(spell_info);
            }
            if (i > 0) {
                if (i == spells_taught.size() - 1)
                    msg += (*GameText)[GENERAL_TEXT_LIST_AND];
                else
                    msg += DATA_COMPGEN(0x0066032c, listSeparator, ", ");
            }
            msg += akSpellTraits[spells_taught[i]].m_name;
        }
        msg += format_string((*GameText)[GENERAL_TEXT_TO_HERO_FORMAT], second_hero->name);
    }

    msg += DATA_COMPGEN(0x006603ec, saveExtensionDot, ".");
    extended_dialog(msg.c_str(), spells_exchanged, -1, -1, 0);
}

VA(0x004a31a0, 0xDF)
DC_ADDRESS(0x093b18, 0xde)
MAC_ADDRESS(0x0aec78, 0x170)
OD_ADDRESS(0x51c210, 0x12c)
DC_LOC(2069, 26)
void advManager::DoEventLeanTo(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    short itemId = cell->GetItemId();

    if (cell->GetLeanToAmount() == 0) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_LEAN_TO_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        gpCurPlayer->LeanToFlags |= 1 << itemId;
    } else {
        short amount = cell->GetLeanToAmount();
        EGameResource resource = cell->GetLeanToResource();
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_LEAN_TO],
                         NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0,
                         -1, 0, -1, 0);
        current_hero->GiveResource(resource, amount);
        cell->SetLeanTo(itemId, 0, WOOD);
        gpCurPlayer->LeanToFlags |= 1 << itemId;
    }
}

VA(0x004a3280, 0x15C)
DC_ADDRESS(0x093bf8, 0x13a)
MAC_ADDRESS(0x0aede8, 0x2ac)
OD_ADDRESS(0x51c470, 0x152)
DC_LOC(2101, 33)
void advManager::DoEventLibrary(hero* current_hero, NewmapCell* cell,
                                bool human_player)
{
    unsigned long visit = 1 << cell->extraInfo;

    if (current_hero->LibraryFlags & visit) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_LIBRARY_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (current_hero->Level
        + current_hero->SSLevel[eSecSkillDiplomacy] * 2 >= 10) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_LIBRARY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        current_hero->AdjustPrimarySkill(ePriSkillAttack, 2);
        current_hero->AdjustPrimarySkill(ePriSkillDefense, 2);
        current_hero->AdjustPrimarySkill(ePriSkillKnowledge, 2);
        current_hero->AdjustPrimarySkill(ePriSkillPower, 2);
        gpGame->SetInfoFlag(LibraryInfo, giCurPlayer);
        current_hero->LibraryFlags |= visit;
        return;
    }
    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_LIBRARY_UNWORTHY],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

DC_ADDRESS(0x093d34, 0x7a)
MAC_ADDRESS(0x0af094, 0x114)
DC_LOC(2140, 12)
void advManager::DoEventLighthouse(NewmapCell* cell,
                                   bool human_player)
{
    if (gpGame->OnSameTeam(gpGame->minePool[cell->extraInfo].playerOwner,
                           giCurPlayer))
        return;
    if (human_player)
        NormalDialog(
            (*AdventureEventText)[ADV_EVENT_TEXT_LIGHTHOUSE],
            NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    gpGame->ClaimMine(cell->extraInfo, giCurPlayer,
                      const_normal_action);
}

TPrimarySkill AI_ChooseMagicSkill(hero* current_hero);

VA(0x004a33e0, 0x1AD)
DC_ADDRESS(0x093db0, 0x1bc)
MAC_ADDRESS(0x0af1a8, 0x330)
OD_ADDRESS(0x51c6f0, 0x1d2)
DC_LOC(2158, 56)
void advManager::DoEventMagicSchool(hero* current_hero, NewmapCell* cell,
                                    type_point point, bool human_player)
{
    if (current_hero->MagicSchoolFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    gpGame->SetInfoFlag(MagicSchoolInfo, giCurPlayer);
    if (gpCurPlayer->resources[GOLD] < 1000) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_NO_GOLD],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    TPrimarySkill skill = ePriSkillPower;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog(
            (*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_CHOOSE],
            NORMAL_DIALOG_CHOOSE_OPTIONAL, -1, -1, RES_PRIMARY_SKILL_POWER, 1,
            RES_PRIMARY_SKILL_KNOWLEDGE, 1, -1, 0, -1, 0);
        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CANCEL:
            return;
        case DIALOG_RETURN_CHOICE_1:
            skill = ePriSkillPower;
            break;
        case DIALOG_RETURN_CHOICE_2:
            skill = ePriSkillKnowledge;
            break;
        }
    } else {
        if (AI_value_of_event(current_hero, point) <= 0)
            return;
        skill = AI_ChooseMagicSkill(current_hero);
    }

    current_hero->AdjustPrimarySkill(skill, 1);
    current_hero->MagicSchoolFlags |= 1 << cell->extraInfo;
    gpCurPlayer->resources[GOLD] -= 1000;
}

VA(0x004a3590, 0x19C)
DC_ADDRESS(0x093f6c, 0x11c)
MAC_ADDRESS(0x0af4d8, 0x330)
OD_ADDRESS(0x51c940, 0x16e)
DC_LOC(2220, 33)
void advManager::DoEventMagicSpring(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    gpGame->SetInfoFlag(MagicSpringInfo, giCurPlayer);
    gpCurPlayer->MagicSpringFlags |= 1 << cell->GetItemId();

    if (!cell->MagicSpringIsFull()) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    int cap = current_hero->GetMaxMana() * 2;
    if (current_hero->mana >= cap) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING_NO_ROOM],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        current_hero->mana = cap;
        cell->FillMagicSpring(false);
    }
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(true, true, true);
}

VA(0x004a3730, 0x17E)
DC_ADDRESS(0x094088, 0x140)
MAC_ADDRESS(0x0af808, 0x304)
OD_ADDRESS(0x51cb50, 0x155)
DC_LOC(2259, 34)
void advManager::DoEventMagicWell(hero* current_hero, NewmapCell* cell,
                                  bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    cell->extraInfo = 0;
    int cap = current_hero->GetMaxMana();
    if (current_hero->mana >= cap) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL_NO_ROOM],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_MAGIC_WELL;
        current_hero->mana = cap;
    }
    gpGame->SetInfoFlag(MagicWellInfo, giCurPlayer);
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(true, true, true);
}

VA(0x004a38b0, 0xE4)
DC_ADDRESS(0x0941c8, 0xac)
MAC_ADDRESS(0x0afb0c, 0x224)
OD_ADDRESS(0x51cd00, 0xda)
DC_LOC(2299, 19)
void advManager::DoEventMercenaryCamp(hero* current_hero, NewmapCell* cell,
                                      bool human_player)
{
    if (current_hero->MercCampFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MERC_CAMP_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player) {
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MERC_CAMP],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_ATTACK, 1, -1, 0, -1, 0, -1, 0);
        }
        current_hero->AdjustPrimarySkill(ePriSkillAttack, 1);
        gpGame->SetInfoFlag(MercCampInfo, giCurPlayer);
        current_hero->MercCampFlags |= 1 << cell->extraInfo;
    }
}

DC_ADDRESS(0x094274, 0x9e)
MAC_ADDRESS(0x0afd30, 0x200)
DC_LOC(2324, 20)
void advManager::DoEventMermaid(hero* current_hero, NewmapCell* cell,
                                bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_MERMAID) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MERMAID_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_MERMAID],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_MERMAID;
        gpGame->SetInfoFlag(MermaidInfo, giCurPlayer);
        current_hero->luckBonus += 1;
    }
}

VA(0x004a39a0, 0x21D)
DC_ADDRESS(0x094314, 0x1c0)
MAC_ADDRESS(0x0aff30, 0x368)
OD_ADDRESS(0x51cf20, 0x2bc)
DC_LOC(2350, 67)
void advManager::DoEventMine(NewmapCell* cell, hero* current_hero,
                             type_point point, bool human)
{
    mine* current_mine = &gpGame->minePool[cell->extraInfo];
    int owner = current_mine->playerOwner;
    if (gpGame->OnSameTeam(owner, giCurPlayer)) {
        if (owner == giCurPlayer && human)
            do_monster_join_dialog(current_hero, &current_mine->m_guards, 1);
        return;
    }

    if (current_mine->m_guards.HasCreatures()) {
        if (human) {
            OverrideBottomView(BVTYPE_NONE, -1);
            UpdBottomView(false, true, true);
            if (current_mine->playerOwner < 0)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_MINE_GUARDED_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            else
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_MINE_DEFENDED_PROMPT],
                    NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (current_mine->playerOwner < 0
            && current_mine->m_guards.GetNumArmies() == 1) {
            int guard_count = current_mine->m_guards.numTroops[0];
            int result = CombatMonsterEvent(
                current_hero, current_mine->m_guards.armies[0],
                &guard_count, cell, point,
                eCreatureNone, 0, 0,
                eCreatureNone, 0, 0);
            if (result) {
                current_mine->m_guards.numTroops[0] = guard_count;
                return;
            }
            current_mine->m_guards.Initialize();
            if (human)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_MINE_CLEARED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else if (DoCombat(point, current_hero, &current_hero->heroArmy,
                            current_mine->playerOwner, NULL, NULL,
                            &current_mine->m_guards, -1, true, false)) {
            return;
        }
        current_hero->restore_cell();
    }

    if (human) {
        int type = current_mine->type;
        NormalDialog(gMineEventText[type], NORMAL_DIALOG_DEFAULT, -1, -1,
                     type, -gMineCharacteristics[type], -1, 0, -1, 0, -1, 0);
    }
    gpGame->ClaimMine(cell->extraInfo, giCurPlayer, const_normal_action);
}

// The SoD reward dialog reads the cell's object type at +0x1e.
// Dreamcast and the SoD jump order agree on NewmapCell* even for
// the neighboring events that only read its packed base.
VA(0x004a3bc0, 0xDC)
DC_ADDRESS(0x0944d4, 0xc8)
MAC_ADDRESS(0x0b0298, 0x168)
OD_ADDRESS(0x51d290, 0x10b)
DC_LOC(2423, 29)
void advManager::DoEventMysticalGarden(hero* current_hero, NewmapCell* cell,
                                       bool human_player)
{
    // Retail records the visit before the empty-garden branch; Dreamcast's
    // GetItemId call follows GiveResource on the reward path instead.
    EGameResource resource = cell->GetGardenResource();
    gpCurPlayer->MysticalGardenFlags |= 1 << cell->GetItemId();

    if (!cell->GardenIsFull()) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MYSTICAL_GARDEN_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    short amount;
    if (resource == GOLD)
        amount = 500;
    else
        amount = 5;
    if (human_player) {
        // Dead in retail (never read; SoD 3.1 /Od 0x51d342, unconfirmed in Complete):
        TAdventureObjectType objectType = cell->type;
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MYSTICAL_GARDEN],
                     NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0,
                     -1, 0, -1, 0);
    }
    current_hero->GiveResource(resource, amount);
    cell->SetGardenEmpty();
}

VA(0x004a3ca0, 0x11C)
DC_ADDRESS(0x09459c, 0x116)
MAC_ADDRESS(0x0b0400, 0x24c)
OD_ADDRESS(0x51d440, 0x11b)
DC_LOC(2458, 24)
void advManager::DoEventOasis(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_OASIS) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_OASIS_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }
    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_OASIS],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    current_hero->flags |= hero::HERO_FLAG_VISITED_OASIS;
    gpGame->SetInfoFlag(OasisInfo, giCurPlayer);
    current_hero->moraleBonus++;
    current_hero->maxMobility += 800;
    current_hero->currMobility += 800;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

VA(0x004a3dc0, 0xE4)
DC_ADDRESS(0x0946b4, 0xac)
MAC_ADDRESS(0x0b064c, 0x224)
OD_ADDRESS(0x51d5b0, 0xda)
DC_LOC(2488, 21)
void advManager::DoEventPowerSchool(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (current_hero->PowerSchoolFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_POWER_SCHOOL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player) {
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_POWER_SCHOOL],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_PRIMARY_SKILL_POWER, 1, -1, 0, -1, 0, -1, 0);
        }
        current_hero->AdjustPrimarySkill(ePriSkillPower, 1);
        gpGame->SetInfoFlag(PowerSchoolInfo, giCurPlayer);
        current_hero->PowerSchoolFlags |= 1 << cell->extraInfo;
    }
}

VA(0x004a3eb0, 0x376)
DC_ADDRESS(0x094760, 0x280)
MAC_ADDRESS(0x0b0870, 0x348)
OD_ADDRESS(0x51d6c0, 0x2d8)
DC_LOC(2515, 80)
void advManager::DoEventPrison(hero* current_hero, NewmapCell* cell,
                               type_point point, bool human_player)
{
    int heroID = cell->extraInfo;
    if (gpGame->heroAllocInfo[heroID]
            != hero::HERO_AVAILABILITY_PRISON) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_PRISON_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        return;
    }

    if (gpCurPlayer->numHeroes >= playerData::HERO_SLOT_COUNT) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_PRISON_HERO_LIMIT],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_PRISON_RESCUE],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);

    bool OldColorCycling = ColorCyclingEnabled;
    ColorCyclingEnabled = false;
    bool OldAnimCtrPaused = animCtrPaused;
    animCtrPaused = true;
    CompleteDraw(false);
    UpdateScreen(0, 0);
    EraseObj(cell, point, true);

    // The hero pool is indexed directly, with no getHero sentinel guard.
    hero* prisoner = &gpGame->heroPool[heroID];
    gpGame->record_show_hero(prisoner, current_hero->playerOwner, point, false);
    prisoner->playerOwner = current_hero->playerOwner;
    gpGame->heroAllocInfo[heroID] = current_hero->playerOwner;
    gpGame->m_heroPoolMap[heroID][current_hero->playerOwner] = true;
    gpCurPlayer->heroes[gpCurPlayer->numHeroes] =
        static_cast<THeroID>(heroID);
    ++gpCurPlayer->numHeroes;
    prisoner->mapX = point.x;
    prisoner->mapY = point.y;
    prisoner->mapZ = point.z;
    prisoner->flags = 0;
    prisoner->facing = MAP_DIRECTION_EAST;
    prisoner->currMobility = prisoner->GetMobility();
    prisoner->maxMobility = prisoner->currMobility;
    cell->type = NOTHING;
    cell->is_trigger = 0;
    prisoner->obscure_cell();

    FizzleCenter(FIZZLE_SOUND_PICKUP);
    animCtrPaused = OldAnimCtrPaused;
    ColorCyclingEnabled = OldColorCycling;

    SendMapChange(&CMCRecruitHero(heroID, point, giCurPlayer));
    advWindow->UpdateHeroLocators(-1, true, true);
}

// The spell is written back BEFORE the hero is asked whether he can carry
// it: set_pyramid clears the guarded bit and re-stamps the same spell in
// one masked read-modify-write, and every later arm reads the local copy.
VA(0x004a4230, 0x28A)
DC_ADDRESS(0x0949e0, 0x2ac)
MAC_ADDRESS(0x0b0bb8, 0x368)
OD_ADDRESS(0x51dab0, 0x2ec)
DC_LOC(2601, 70)
void advManager::do_event_pyramid(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_PYRAMID_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (!cell->pyramid_is_guarded()) {
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_PYRAMID_ROBBED],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_BAD_LUCK, 0, RES_BAD_LUCK, 0, -1, 0, -1, 0);
        if (!(current_hero->flags & hero::HERO_FLAG_EMPTY_PYRAMID)) {
            current_hero->flags |= hero::HERO_FLAG_EMPTY_PYRAMID;
            current_hero->luckBonus -= 2;
        }
        return;
    }

    int gold_golems = 40;
    if (CombatMonsterEvent(current_hero, eCreatureGoldGolem, &gold_golems, cell, point,
                           eCreatureDiamondGolem, 20, 2,
                           eCreatureNone, 0, 0))
        return;
    current_hero->CheckLevel();

    char cText[500];
    SpellID spell = cell->get_pyramid_spell();
    sprintf(cText, DATA_COMPGEN(0x00677750, quotedNameFormat, "%s'%s'."),
            (*AdventureEventText)[ADV_EVENT_TEXT_PYRAMID_SPELL_PREFIX],
            akSpellTraits[spell].m_name);
    cell->set_pyramid(false, SpellID(spell));

    if (!current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        if (human_player) {
            strcat(cText, (*AdventureEventText)[
                              ADV_EVENT_TEXT_PYRAMID_NO_SPELLBOOK_SUFFIX]);
            NormalDialog(cText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
    } else if (akSpellTraits[spell].m_level
               > current_hero->SSLevel[eSecSkillWisdom] + 2) {
        if (human_player) {
            strcat(cText, (*AdventureEventText)[
                              ADV_EVENT_TEXT_PYRAMID_NO_WISDOM_SUFFIX]);
            NormalDialog(cText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
    } else {
        current_hero->AddSpell(spell);
        if (human_player)
            NormalDialog(cText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_SPELL, spell,
                         -1, 0, -1, 0, -1, 0);
    }
}

// The visit bit is one named mask expression, reused for the write-back.
VA(0x004a44c0, 0x136)
DC_ADDRESS(0x094c8c, 0xf6)
MAC_ADDRESS(0x0b0f20, 0x280)
OD_ADDRESS(0x51df20, 0x150)
DC_LOC(2677, 26)
void advManager::DoEventRallyFlag(hero* current_hero, NewmapCell* cell,
                                  bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_RALLY_FLAG_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_RALLY_FLAG],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_GOOD_MORALE, 0, RES_GOOD_LUCK, 0, -1, 0, -1, 0);
    current_hero->flags |= hero::HERO_FLAG_VISITED_RALLY_FLAG;
    gpGame->SetInfoFlag(RallyFlagInfo, giCurPlayer);
    current_hero->moraleBonus++;
    current_hero->luckBonus++;
    current_hero->maxMobility += 400;
    current_hero->currMobility += 400;
    advWindow->UpdateHeroLocators(-1, false, false);
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(true, true, true);
}

void AI_RecruitRefugees(hero* current_hero, TCreatureType type, short& number);

VA(0x004a4600, 0x17C)
DC_ADDRESS(0x094d84, 0x11e)
MAC_ADDRESS(0x0b11a0, 0x194)
OD_ADDRESS(0x51e0d0, 0x12a)
DC_LOC(2709, 31)
void advManager::DoEventRefugeeCamp(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (!human_player && cell->extraInfo == 0)
        return;
    if (human_player) {
        if (cell->extraInfo == 0) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_REFUGEE_CAMP_EMPTY_FORMAT],
                    gQuickViewText[cell->type]);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
            return;
        }
        sprintf(gText,
                (*AdventureEventText)[ADV_EVENT_TEXT_REFUGEE_CAMP_RECRUIT_FORMAT],
                gQuickViewText[cell->type],
                GetArmyName(cell->objectIndex, 2));
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    }

    cell->extraInfo = RecruitEvent(current_hero,
        TCreatureType(cell->objectIndex), cell->extraInfo);
}

VA(0x004a4780, 0x45D)
DC_ADDRESS(0x094ea4, 0x288)
MAC_ADDRESS(0x0b1334, 0x300)
OD_ADDRESS(0x51e250, 0x29d)
DC_LOC(2746, 72)
void advManager::DoCustomResource(NewmapCell* cell, hero* current_hero,
                                  type_point point, bool human_player)
{
    TreasureData* treasure = get_treasure_data(cell);
    int type = cell->objectIndex;
    int amount = cell->extraInfo & 0x7ffff;
    if (type == GOLD)
        amount = amount * 100;

    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        if (human_player) {
            if (treasure->Message.length() > 0) {
                OverrideBottomView(BVTYPE_NONE, -1);
                UpdBottomView(false, true, true);
                NormalDialog(treasure->Message.c_str(), NORMAL_DIALOG_YESNO,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                    return;
            }
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (!DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                      &treasure->Guardians, -1, true, false)) {
            current_hero->CheckLevel();
            current_hero->GiveResource(type, amount);
            if (human_player) {
                char prompt[200];
                strcpy(prompt, gResourceNames[type]);
                prompt[0] = tolower(prompt[0]);
                sprintf(gText,
                        (*AdventureEventText)[ADV_EVENT_TEXT_RESOURCE_PICKUP_FORMAT],
                        prompt);
                BVResMsg(gText, type, amount);
            }
            EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        }
        return;
    }

    if (human_player) {
        if (treasure->Message.length() > 0)
            NormalDialog(treasure->Message.c_str(), NORMAL_DIALOG_DEFAULT,
                         -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        char prompt[52];
        strcpy(prompt, gResourceNames[type]);
        prompt[0] = tolower(prompt[0]);
        sprintf(gText,
                (*AdventureEventText)[ADV_EVENT_TEXT_RESOURCE_PICKUP_FORMAT],
                prompt);
        BVResMsg(gText, type, amount);
    }
    current_hero->GiveResource(type, amount);
    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// EraseAndFizzle is inlined here exactly as in the campfire, and runs
// whether or not anyone was watching.
VA(0x004a4be0, 0x1D9)
DC_ADDRESS(0x09512c, 0xc6)
MAC_ADDRESS(0x0b1634, 0x128)
OD_ADDRESS(0x51e5a0, 0x100)
DC_LOC(2825, 31)
void advManager::DoEventResource(NewmapCell* cell, hero* current_hero,
                                 type_point point, bool human_player)
{
    if (cell->IsCustomized()) {
        DoCustomResource(cell, current_hero, point, human_player);
        return;
    }

    int type = cell->objectIndex;
    int amount;
    if (type == GOLD)
        amount = cell->extraInfo * 100;
    else
        amount = cell->extraInfo;
    current_hero->GiveResource(type, amount);

    if (human_player) {
        char prompt[200];
        strcpy(prompt, gResourceNames[type]);
        prompt[0] = tolower(prompt[0]);
        sprintf(gText,
                (*AdventureEventText)[ADV_EVENT_TEXT_RESOURCE_PICKUP_FORMAT],
                prompt);
        BVResMsg(gText, type, amount);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// ONE text row serves all three arms; only the picture pair differs. The
// secondary-skill arm's picture EXTRA is an icon index computed from the
// skill and the level it just reached, which is why the mastery byte is
// read back after GiveSS rather than before it.
VA(0x004a4dc0, 0x263)
DC_ADDRESS(0x0951f4, 0x1d8)
MAC_ADDRESS(0x0b175c, 0x238)
OD_ADDRESS(0x51e6e0, 0x1b7)
DC_LOC(2863, 49)
void advManager::DoEventScholar(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    ScholarAwards award = cell->GetScholarAward();
    if (award == const_scholar_spell) {
        SpellID spell = cell->GetScholarSpell();
        if (current_hero->is_in_spellbook(spell)
            || akSpellTraits[spell].m_level
                   > current_hero->SSLevel[eSecSkillWisdom] + 2
            || !current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
            award = const_scholar_primary_skill;
        } else {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                             NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
            current_hero->AddSpell(spell);
        }
    }
    if (award == const_scholar_secondary_skill) {
        int skill = cell->GetScholarSecondarySkill();
        if (!current_hero->GiveSS(skill, 1)) {
            award = const_scholar_primary_skill;
        } else {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                    NORMAL_DIALOG_DEFAULT, -1, -1, RES_SECONDARY_SKILL,
                    skill * 3 + current_hero->SSLevel[skill] + 2,
                    -1, 0, -1, 0, -1, 0);
        }
    }

    if (award == const_scholar_primary_skill) {
        int primary = cell->GetScholarPrimarySkill();
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         primary + RES_PRIMARY_SKILL_ATTACK, 1, -1, 0, -1, 0,
                         -1, 0);
        current_hero->AdjustPrimarySkill(primary, 1);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a5030, 0x26E)
DC_ADDRESS(0x0953cc, 0x198)
MAC_ADDRESS(0x0b1994, 0x228)
DC_LOC(2918, 41)
void advManager::DoEventSeaChest(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    int reward;
    type_artifact artifact;
    reward = cell->GetSeaChestReward();
    if (reward == const_sea_chest_artifact
        && current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        reward = const_sea_chest_gold;

    switch (reward) {
    case const_sea_chest_artifact:
        artifact.type = cell->GetSeaChestArtifact();
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_ARTIFACT_FORMAT],
                    akArtifactTraits[artifact.type].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifact.type,
                         RES_SMALL_GOLD, 1000, -1, 0, -1, 0);
        }
        current_hero->GiveArtifact(artifact, 1, true);
        current_hero->GiveResource(GOLD, 1000);
        if (!human_player)
            AI_equip_artifacts(current_hero);
        break;
    case const_sea_chest_gold:
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_GOLD],
                         NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, 1500, -1, 0,
                         -1, 0, -1, 0);
        current_hero->GiveResource(GOLD, 1500);
        break;
    case const_sea_chest_nothing:
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// Dead in retail (redundant; SoD 3.1 /Od 0x51ec50, unconfirmed in Complete):
// the artifact's spell set again to none after its constructor did.
VA(0x004a52a0, 0x1DE)
DC_ADDRESS(0x095564, 0xea)
MAC_ADDRESS(0x0b1bbc, 0x174)
OD_ADDRESS(0x51ec50, 0x115)
DC_LOC(2965, 25)
void advManager::DoEventSurvivor(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_SHIPWRECK_SURVIVOR_ARTIFACT_FORMAT],
                    akArtifactTraits[cell->extraInfo].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, cell->extraInfo, -1, 0, -1, 0, -1, 0);
        }
        type_artifact artifact;
        artifact.type = TArtifact(cell->extraInfo);
        artifact.spell = eSpellNone;
        current_hero->GiveArtifact(artifact, 1, true);
        if (!human_player)
            AI_equip_artifacts(current_hero);
    } else {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_SHIPWRECK_SURVIVOR_BACKPACK_FULL],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// The gold arm formats a general-text row with the pooled "%s." while the
// artifact arm joins an advevent.txt fragment to the artifact name with
// "%s %s" - two different resources in one body, which is what makes the
// two text pointers different globals.
VA(0x004a5480, 0x187)
DC_ADDRESS(0x095650, 0x1ac)
MAC_ADDRESS(0x0b1d30, 0x244)
OD_ADDRESS(0x51edb0, 0x1b9)
DC_LOC(2996, 36)
void advManager::DoEventSkeleton(hero* current_hero, NewmapCell* cell,
                                 bool human_player)
{
    if (cell->SkeletonHasTreasure()) {
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact(TArtifact(cell->GetSkeletonArtifact()));
            if (human_player) {
                sprintf(gText,
                        DATA_COMPGEN(0x00660344, twoWordFormat, "%s %s"),
                        (*AdventureEventText)[ADV_EVENT_TEXT_SKELETON_ARTIFACT_PREFIX],
                        akArtifactTraits[artifact.type].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_ARTIFACT, artifact.type, -1, 0, -1, 0,
                             -1, 0);
            }
            current_hero->GiveArtifact(artifact, 1, true);
            if (!human_player)
                AI_equip_artifacts(current_hero);
        } else {
            if (human_player) {
                sprintf(gText,
                        DATA_COMPGEN(0x00677758, sentenceFormat, "%s."),
                        (*GameText)[GENERAL_TEXT_TREASURE_CAPTION]);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, 1000,
                             -1, 0, -1, 0, -1, 0);
            }
            current_hero->GiveResource(GOLD, 1000);
        }
        cell->SetSkeleton(cell->GetItemId(), false, -1);
    } else {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SKELETON_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }

    gpCurPlayer->DeadGuyFlags |= 1 << cell->GetItemId();
}

VA(0x004a5610, 0x346)
DC_ADDRESS(0x0957fc, 0x236)
MAC_ADDRESS(0x0b1f74, 0x3fc)  // DC identity + unique call/CFG stream
DC_LOC(3039, 47)
void advManager::DoEventShrine(hero* current_hero, NewmapCell* cell,
                               const char* prompt, GlobalInfoFlags type,
                               bool human_player)
{
    SpellID spell = cell->GetShrineSpell();
    std::string result;

    if (human_player)
        result = format_string("%s'%s'.", prompt,
                               akSpellTraits[spell].m_name);

    gpGame->SetInfoFlag(type, giCurPlayer);
    cell->SetCellVisited(current_hero->playerOwner);
    // FLAGGED FOR CLEANUP (accepted for 100%, 2026-12-14): the SoD 3.1 /Od
    // body (0x51f0d0) has no statement here and reads SSLevel[eSecSkillWisdom]
    // directly below (exact at /Od). The game keeps SetInfoFlag's GetTeam
    // call out of line (0x4a56b9); this discarded c_str() and the
    // get_secondary_skill call add the two free inline candidate sites that
    // needs (state oracle: 2..12 free sites after SetInfoFlag, or GetTeam
    // cost +4..+48). Either alone is not enough (94.10). English SoD 3.1
    // (0x4a5899) also calls GetTeam out of line, so the missing state is not
    // this function's source. Dreamcast's scope depths give GetTeam an
    // if/else body (game.h:866-872); that form makes this function exact
    // without the lever but drops type_AI_player::buy_creatures to 93.10,
    // philai's MoveHero to 95.92 and CheckForArtifactWin to 99.75.
    result.c_str();

    if (current_hero->is_in_spellbook(spell)) {
        if (!human_player)
            return;
        result += (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_SPELL_KNOWN_SUFFIX];
        NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    if (!current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        if (human_player) {
            result += (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_NO_SPELLBOOK_SUFFIX];
            NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (akSpellTraits[spell].m_level
        > current_hero->get_secondary_skill(eSecSkillWisdom) + 2) {
        if (human_player) {
            result += (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_NO_WISDOM_SUFFIX];
            NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (human_player)
        NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
    current_hero->AddSpell(spell);
}

int AI_VisitSirens(const hero* current_hero, armyGroup& army);

VA(0x004a5980, 0x100)
DC_ADDRESS(0x095a34, 0x11e)
MAC_ADDRESS(0x0b2370, 0x18c)
OD_ADDRESS(0x51f420, 0x13f)
DC_LOC(3092, 34)
void advManager::DoEventSiren(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_SIRENS) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SIRENS_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    int experience = AI_VisitSirens(current_hero, current_hero->heroArmy);
    if (experience) {
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_SIRENS_EXPERIENCE_FORMAT],
                    experience);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
        current_hero->GiveExperience(experience, 1, true);
    } else {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SIRENS_NO_LOSS],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }
    current_hero->flags |= hero::HERO_FLAG_VISITED_SIRENS;
}

VA(0x004a5a80, 0x41E)
DC_ADDRESS(0x095b54, 0x2c0)
MAC_ADDRESS(0x0b24fc, 0x328)  // dc-bracket forced, ret 0x10=p5
OD_ADDRESS(0x51f5b0, 0x2f5)
DC_LOC(3133, 67)
void advManager::DoCustomSpellScroll(hero* current_hero, NewmapCell* cell,
                                     type_point point, bool human_player)
{
    TreasureData* treasure = get_treasure_data(cell);
    SpellID spell = SpellID(cell->extraInfo & 0xff);
    // DC events.cpp:3136-3137 calls type_artifact(SpellID) for this scroll.
    type_artifact artifact(spell);

    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        if (human_player) {
            if (treasure->Message.length() > 0) {
                NormalDialog(treasure->Message.c_str(), NORMAL_DIALOG_YESNO,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                    return;
            }
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (!DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                      &treasure->Guardians, -1, true, false)) {
            current_hero->CheckLevel();
            if (human_player) {
                sprintf(gText,
                        (*AdventureEventText)[ADV_EVENT_TEXT_GUARDED_REWARD_FORMAT],
                        akSpellTraits[spell].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
            }
            current_hero->GiveArtifact(artifact, 1, true);
            if (!human_player)
                AI_equip_artifacts(current_hero);
            EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        }
        return;
    }

    if (human_player) {
        if (treasure->Message.length() > 0) {
            NormalDialog(treasure->Message.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
        } else {
            std::string text;
            text = format_string((*AdventureEventText)[ADV_EVENT_TEXT_SPELL_SCROLL_FORMAT],
                                 akSpellTraits[spell].m_name);
            NormalDialog(text.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
        }
    }
    current_hero->GiveArtifact(artifact, 1, true);
    if (!human_player)
        AI_equip_artifacts(current_hero);
    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

VA(0x004a5ea0, 0x1F9)
DC_ADDRESS(0x095e14, 0x102)
MAC_ADDRESS(0x0b2824, 0x190)
OD_ADDRESS(0x51f970, 0x142)
DC_LOC(3207, 33)
void advManager::DoEventSpellScroll(hero* current_hero, NewmapCell* cell,
                                    type_point point, bool human_player)
{
    if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    if (cell->IsCustomized()) {
        DoCustomSpellScroll(current_hero, cell, point, human_player);
        return;
    }

    SpellID spell = SpellID(cell->extraInfo);
    // DC events.cpp calls the same scroll constructor in the ordinary arm.
    type_artifact scroll(spell);
    if (human_player) {
        sprintf(gText,
                (*AdventureEventText)[ADV_EVENT_TEXT_SPELL_SCROLL_FORMAT],
                akSpellTraits[spell].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_SPELL, spell,
                     -1, 0, -1, 0, -1, 0);
    }
    current_hero->GiveArtifact(scroll, 1, true);
    if (!human_player)
        AI_equip_artifacts(current_hero);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// Dead in retail (never read; SoD 3.1 /Od 0x51fb10, unconfirmed in Complete):
// the two grant constants' own storage. The or-assigned movement grant and the
// dialog switch under `if (human_player)` are /Od's form.
VA(0x004a60a0, 0x160)
DC_ADDRESS(0x095f18, 0x194)
MAC_ADDRESS(0x0b29b4, 0x23c)
OD_ADDRESS(0x51fb10, 0x1b9)
DC_LOC(3246, 56)
void advManager::DoEventStables(hero* current_hero, NewmapCell* cell,
                                bool human_player)
{
    const int movementGranted = STABLES_MOVEMENT;
    const int upgradeGranted = STABLES_UPGRADE;
    char granted = STABLES_NOTHING;

    if (!(current_hero->flags & hero::HERO_FLAG_VISITED_STABLES)) {
        current_hero->flags |= hero::HERO_FLAG_VISITED_STABLES;
        current_hero->maxMobility += stables_bonus;
        current_hero->currMobility += stables_bonus;
        if (human_player)
            advWindow->UpdateHeroLocators(-1, true, true);
        granted |= movementGranted;
    }
    // The reward dialogs below show the Champion as their picture.
    if (current_hero->CreatureTypeCount(eCreatureCavalier)) {
        current_hero->UpgradeCreatures(eCreatureCavalier, eCreatureChampion);
        granted |= upgradeGranted;
    }

    if (human_player) {
        switch (granted) {
        case STABLES_NOTHING:
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_STABLES_NOTHING],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case STABLES_MOVEMENT:
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_STABLES_MOVEMENT],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        case STABLES_UPGRADE:
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_STABLES_UPGRADE],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_MONSTER, eCreatureChampion, -1, 0, -1, 0, -1, 0);
            break;
        case STABLES_MOVEMENT_AND_UPGRADE:
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_STABLES_BOTH],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_MONSTER, eCreatureChampion, -1, 0, -1, 0, -1, 0);
            break;
        }
    }
}

VA(0x004a6200, 0x12C)
DC_ADDRESS(0x0960ac, 0x12e)
MAC_ADDRESS(0x0b2bf0, 0x280)
OD_ADDRESS(0x51fd40, 0x170)
DC_LOC(3308, 34)
void advManager::DoEventTemple(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    if ((current_hero->flags & hero::HERO_FLAG_VISITED_TEMPLE)
        || (current_hero->flags & hero::HERO_FLAG_TEMPLE_SUNDAY)) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_TEMPLE_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        gpGame->SetInfoFlag(TempleInfo, giCurPlayer);
        if (gpGame->day == DAY_OF_WEEK_SUNDAY) {
            current_hero->flags |= hero::HERO_FLAG_TEMPLE_SUNDAY;
            current_hero->moraleBonus += 2;
            if (human_player)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_TEMPLE],
                    NORMAL_DIALOG_DEFAULT, -1, -1,
                    RES_GOOD_MORALE, 0, RES_GOOD_MORALE, 0, -1, 0, -1, 0);
        } else {
            current_hero->flags |= hero::HERO_FLAG_VISITED_TEMPLE;
            current_hero->moraleBonus++;
            if (human_player)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_TEMPLE],
                    NORMAL_DIALOG_DEFAULT, -1, -1,
                    RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
        }
    }
}

VA(0x004a6330, 0x106)
DC_ADDRESS(0x0961dc, 0x100)
MAC_ADDRESS(0x0b2e70, 0x274)
OD_ADDRESS(0x51ff10, 0x106)
DC_LOC(3349, 22)
void advManager::DoEventTrainingGrounds(hero* current_hero, NewmapCell* cell,
                                        bool human_player)
{
    if (current_hero->TrainingGroundFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_TRAINING_GROUNDS_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    int amount = static_cast<int>(current_hero->GetExperienceBonusFactor()
                                  * 1000.0f);
    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_TRAINING_GROUNDS],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_EXPERIENCE, amount, -1, 0, -1, 0, -1, 0);
    current_hero->GiveExperience(amount, 0, true);
    current_hero->TrainingGroundFlags |= 1 << cell->extraInfo;
    // The `game* g` spelling, as in do_event_watering_hole.
    gpGame->SetInfoFlag(TrainingGroundsInfo, giCurPlayer);
    current_hero->CheckLevel();
}

// The AI arm of DoTreasureDialog reaches this philai helper before the
// declaration accompanying its later tree-of-knowledge callers.
bool AI_choose_resource_or_experience(const hero* current_hero,
                                      EGameResource resource,
                                      int cost, int value);

// The treasure chest's gold-or-experience offer: both callers are
// DoEventTreasure's (the campfire pays directly).
VA(0x004a6440, 0xD8)
DC_ADDRESS(0x0962dc, 0xfc)
MAC_ADDRESS(0x0b30e4, 0x174)  // dc-bracket forced, ret 0xc=p4
OD_ADDRESS(0x520060, 0x113)
DC_LOC(3377, 31)
void advManager::DoTreasureDialog(hero* current_hero, int amount,
                                  bool human_player)
{
    bool takeGold;
    int experience = static_cast<int>(static_cast<float>(amount - 500)
                                      * current_hero->GetExperienceBonusFactor());

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog(
            (*AdventureEventText)[ADV_EVENT_TEXT_TREASURE_GOLD_OR_EXPERIENCE],
            NORMAL_DIALOG_CHOOSE, -1, -1, GOLD, amount, RES_EXPERIENCE,
            experience, 1, 0, -1, 0);
        takeGold = gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT
            || gpWindowManager->dialogReturn == DIALOG_RETURN_CHOICE_1;
    } else {
        takeGold = AI_choose_resource_or_experience(current_hero, GOLD, amount,
                                                experience);
    }

    if (takeGold)
        current_hero->GiveResource(GOLD, amount);
    else
        current_hero->GiveExperience(experience, 0, true);
}

// The chest is the only object in this file that ends with CheckLevel -
// DoTreasureDialog can pay experience instead of gold, so the hero may
// have levelled by the time the fizzle is over.
VA(0x004a6520, 0x1ED)
DC_ADDRESS(0x0963d8, 0xea)
MAC_ADDRESS(0x0b3258, 0x164)
OD_ADDRESS(0x5201c0, 0x124)
DC_LOC(3414, 33)
void advManager::DoEventTreasure(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    if (cell->TreasureIsArtifact()) {
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact(cell->GetTreasureArtifact());
            if (human_player) {
                sprintf(gText,
                        (*AdventureEventText)[ADV_EVENT_TEXT_TREASURE_ARTIFACT_FORMAT],
                        akArtifactTraits[artifact.type].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_ARTIFACT, artifact.type, -1, 0, -1, 0,
                             -1, 0);
            }
            current_hero->GiveArtifact(artifact, 1, true);
            if (!human_player)
                AI_equip_artifacts(current_hero);
        } else {
            DoTreasureDialog(current_hero, 1000, human_player);
        }
    } else {
        DoTreasureDialog(current_hero, cell->GetTreasureSize(), human_player);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    current_hero->CheckLevel();
}

// The visit mask `1 << GetItemId()` is one named local, read back for the
// write-back after the award.
VA(0x004a6710, 0x29D)
DC_ADDRESS(0x0964c4, 0x2be)
MAC_ADDRESS(0x0b33bc, 0x480)
OD_ADDRESS(0x5203c0, 0x302)
DC_LOC(3454, 73)
void advManager::DoEventTreeOfKnowledge(hero* current_hero,
                                        NewmapCell* cell,
                                        bool human_player)
{
    short itemId = cell->GetItemId();
    if (current_hero->TreeOfKnowledgeFlags & (1 << itemId)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    gpGame->SetInfoFlag(TreeOfKnowledgeInfo, giCurPlayer);
    int experience = current_hero->GetExperienceIncrement();

    switch (cell->GetTreePrice()) {
    case const_tree_wants_nothing:
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_FREE],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_EXPERIENCE, -1, -1, 0, -1, 0,
                -1, 0);
        break;
    case const_tree_wants_gold:
        if (gpCurPlayer->resources[GOLD] < 2000) {
            if (human_player)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_NO_GOLD],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        if (human_player) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_GOLD_PROMPT],
                NORMAL_DIALOG_YESNO, -1, -1, RES_EXPERIENCE, -1, -1, 0, -1, 0,
                -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                return;
        } else if (AI_choose_resource_or_experience(current_hero, GOLD, 2000,
                                                    experience)) {
            return;
        }
        gpCurPlayer->resources[GOLD] -= 2000;
        break;
    case const_tree_wants_gems:
        if (gpCurPlayer->resources[GEMS] < 10) {
            if (human_player)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_NO_GEMS],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return;
        }
        if (human_player) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_GEMS_PROMPT],
                NORMAL_DIALOG_YESNO, -1, -1, RES_EXPERIENCE, -1, -1, 0, -1, 0,
                -1, 0);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                return;
        } else if (AI_choose_resource_or_experience(current_hero, GEMS, 10,
                                                    experience)) {
            return;
        }
        gpCurPlayer->resources[GEMS] -= 10;
        break;
    }

    current_hero->GiveExperience(experience, 0, true);
    current_hero->TreeOfKnowledgeFlags |= 1 << itemId;
    current_hero->CheckLevel();
}

VA(0x004a69b0, 0x178)
DC_ADDRESS(0x096784, 0x210)
MAC_ADDRESS(0x0b383c, 0x204)
OD_ADDRESS(0x520790, 0x1ab)
DC_LOC(3533, 39)
void advManager::DoEventWagon(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    cell->SetCellVisited(current_hero->playerOwner);
    if (!cell->WagonIsFull()) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WAGON_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        return;
    }

    if (cell->WagonHasArtifact()
        && current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        type_artifact artifact(cell->GetWagonArtifact());
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_WAGON_ARTIFACT_FORMAT],
                    akArtifactTraits[artifact.type].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT,
                         artifact.type, -1, 0, -1, 0, -1, 0);
        }
        current_hero->GiveArtifact(artifact, 1, true);
        if (!human_player)
            AI_equip_artifacts(current_hero);
    } else {
        EGameResource resource = cell->GetWagonResource();
        short amount = cell->GetWagonAmount();
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WAGON_RESOURCE],
                         NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0,
                         -1, 0, -1, 0);
        current_hero->GiveResource(resource, amount);
    }
    cell->EmptyWagon();
}

VA(0x004a6b30, 0x12A)
DC_ADDRESS(0x096994, 0x180)
MAC_ADDRESS(0x0b3a40, 0x1d8)
OD_ADDRESS(0x520ad0, 0x18f)
DC_LOC(3579, 40)
void advManager::monsters_give_reward(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (!cell->IsCustomized())
        return;

    MonsterData* reward = &map->CustomMonsterList[cell->monster_info.index];
    if (reward->Artifact != eArtifactNone) {
        if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
            if (human_player)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            if (human_player)
                NormalDialog("", NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT,
                             reward->Artifact, -1, 0, -1, 0, -1, 0);
            current_hero->GiveArtifact(type_artifact(reward->Artifact), 1,
                                       true);
            if (!human_player)
                AI_equip_artifacts(current_hero);
        }
    }

    for (short resource = 0; resource < NUM_RESOURCES; resource++) {
        if (reward->ResQty[resource]) {
            if (human_player)
                NormalDialog("", NORMAL_DIALOG_DEFAULT, -1, -1, resource,
                             reward->ResQty[resource], -1, 0, -1, 0, -1, 0);
            current_hero->GiveResource(resource, reward->ResQty[resource]);
        }
    }
}

// EraseAndFizzle is inlined here, and FizzleCenter inside it in turn: the
// save/force/restore bracket and the 224x224 kill fade appear in this
// function, with the fizzle's gCompleteDrawEnabled gate as an `if` around
// the block.
VA(0x004a6c60, 0x188)
DC_ADDRESS(0x096b14, 0x104)
MAC_ADDRESS(0x0b3c18, 0x10c)
OD_ADDRESS(0x520cd0, 0xcf)
DC_LOC(3627, 21)
void advManager::monsters_fight(hero* current_hero, NewmapCell* cell,
                               type_point point, bool human_player)
{
    TCreatureType type;
    type = TCreatureType(cell->objectIndex);
    int amount = cell->monster_info.qty;
    int survived = CombatMonsterEvent(current_hero, type, &amount,
                                      cell, point,
                                      eCreatureNone, 0, 0,
                                      eCreatureNone, 0, 0);
    cell->monster_info.qty = amount;

    if (!survived) {
        monsters_give_reward(current_hero, cell, human_player);
        if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                current_hero, point)) {
            CheckEndGame(0);
        }
    }

    if (amount == 0) {
        EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    }
}

bool AI_bribe_monsters(const hero* current_hero, NewmapCell* cell,
                       TCreatureType type, short amount,
                       long gold_cost);
void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);

// EraseAndFizzle is inlined here exactly as in monsters_fight.

// The two monsters_fight calls are separate sites: the human arm forwards
// `human_player` and the AI arm the literal false.
// SoD 3.1 /Od 0x520de0 form: the AI arm passes human_player, which retail
// folds to false.
VA(0x004a6df0, 0x20B)
DC_ADDRESS(0x096c18, 0x13c)
MAC_ADDRESS(0x0b3d24, 0x18c)
OD_ADDRESS(0x520de0, 0x130)
DC_LOC(3655, 36)
void advManager::monsters_flee(hero* current_hero, NewmapCell* cell,
                              type_point point, bool human_player)
{
    TCreatureType type;
    type = TCreatureType(cell->objectIndex);

    if (human_player) {
        sprintf(gText,
                (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_FLEE_FORMAT],
                GetArmyName(type, 2));
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            monsters_fight(current_hero, cell, point, human_player);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) > 0) {
        monsters_fight(current_hero, cell, point, human_player);
        return;
    }

    gpGame->worldMap.notifyMonsterDefeated(point, current_hero->playerOwner);
    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
            current_hero, point))
        CheckEndGame(0);
}

// Joining is the same three steps in both surviving-army handlers: tell
// the map's object records the tile changed hands, put the creatures in
// the hero's army, and report the overflow when they do not fit - the
// human through townmgr's dialog, the AI through its own appraisal.
// monsters_give_reward then runs whatever happened to the army.
VA(0x004a7000, 0x248)
DC_ADDRESS(0x096d54, 0x198)
MAC_ADDRESS(0x0b3eb0, 0x1fc)
OD_ADDRESS(0x520f60, 0x198)
DC_LOC(3698, 32)
bool advManager::monsters_join(hero* current_hero, NewmapCell* cell,
                              type_point point, bool want_to_fight,
                              bool human_player)
{
    TCreatureType iMonType;
    iMonType = TCreatureType(cell->objectIndex);
    int numMons = cell->monster_info.qty;

    if (human_player) {
        sprintf(gText,
                (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_JOIN_FORMAT],
                GetArmyName(iMonType, 2));
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            if (human_player && want_to_fight)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_INSULTED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return false;
        }
    }

    gpGame->worldMap.notifyMonsterDefeated(point, current_hero->playerOwner);
    if (!current_hero->heroArmy.Add(iMonType, numMons, -1)) {
        if (human_player)
            do_monster_join_dialog(current_hero, iMonType, numMons);
        else
            AI_join_decision(current_hero, iMonType, numMons);
    }

    monsters_give_reward(current_hero, cell, human_player);
    if (human_player)
        UpdBottomView(true, true, true);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    return true;
}

// The prompt is split by count, and the plural form is built in two
// pieces: the lead-in is copied whole into gText and the (count, name,
// gold) tail is formatted into a 300-byte local and appended. Both forms
// carry the price as an iResType1 GOLD picture on the dialog.
// The insult test repeats human_player, as the /Od SoD 3.1 body (0x521160)
// does (byte-flat here). Its stack homes are a TU handle-state window
// (99.95 outside it: exact at +3..+63 handles before akCreatureTypeTraits).
// 2026-12-12 (lane OW): the SoD 3.1 initializers without `focusable` (border,
// textWidget, iconWidget: three handles fewer) put it at 99.95; SoD's third
// CNetPlayerInfo constructor argument (struct.h) and Dreamcast's
// widget::EQualifiers bring it back.
VA(0x004a7250, 0x36F)
DC_ADDRESS(0x096eec, 0x258)
MAC_ADDRESS(0x0b40ac, 0x330)
DC_LOC(3738, 61)
bool advManager::monsters_sell_out(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool want_to_fight,
                                 bool human_player)
{
    TCreatureType iMonType;
    iMonType = TCreatureType(cell->objectIndex);
    int numMons = cell->monster_info.qty;
    int cost = akCreatureTypeTraits[iMonType].cost[GOLD] * numMons;

    if (cost > gpGame->player[current_hero->playerOwner].resources[GOLD])
        return false;

    if (!human_player) {
        if (!AI_bribe_monsters(current_hero, cell, iMonType, numMons, cost))
            return false;
    } else {
        if (numMons == 1) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_ONE_FORMAT],
                    GetArmyName(iMonType, 1), cost);
        } else {
            char text[300];
            strcpy(gText, (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_PREFIX]);
            // The Chinese SoD 3.1 game passes numMons instead of 2 (0x52125e);
            // English SoD 3.0, 3.1 and 3.2 pass 2 as Complete does.
            sprintf(text,
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_MANY_FORMAT],
                    numMons, GetArmyName(iMonType, numMons), cost);
            strcat(gText, text);
        }
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, GOLD, cost, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            if (human_player && want_to_fight)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_INSULTED],
                    NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            return false;
        }
    }

    gpGame->worldMap.notifyMonsterDefeated(point, current_hero->playerOwner);
    gpGame->player[current_hero->playerOwner].resources[GOLD] -= cost;
    if (!current_hero->heroArmy.Add(iMonType, numMons, -1)) {
        if (human_player)
            do_monster_join_dialog(current_hero, iMonType, numMons);
        else
            AI_join_decision(current_hero, iMonType, numMons);
    }

    monsters_give_reward(current_hero, cell, human_player);
    if (human_player) {
        advWindow->UpdateResourceDisplay(true, true);
        UpdBottomView(true, true, true);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    return true;
}

// The Armageddon's Blade content switch is shared with getCreatureAlignment. The
// upgrade path below still tests base elementals separately because the four
// base elementals have no upgrade in the older game version.
VA(0x004a75c0, 0xFD)
DC_ADDRESS(0x097144, 0xe4)
MAC_ADDRESS(0x0b43dc, 0x154)
OD_ADDRESS(0x5214d0, 0xfa)
DC_LOC(3805, 35)
int advManager::get_like_modifier(hero* current_hero, TCreatureType creature)
{
    int kinCount = 0;
    int armyCount = 0;
    TCreatureType like;
    TCreatureType type;

    int alignment = gpGame->getAlignment(creature);
    if (alignment == -1) {
        like = eCreatureNone;
    } else {
        like = gpGame->upgradedCreatureType(creature);
        if (like == eCreatureNone)
            like = gpGame->downgradedCreatureType(creature);
    }

    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (current_hero->heroArmy.numTroops[i] > 0) {
            armyCount += current_hero->heroArmy.numTroops[i];
            type = current_hero->heroArmy.armies[i];
            if (type == creature || type == like)
                kinCount += current_hero->heroArmy.numTroops[i] * 2;
        }
    }

    if (kinCount == 0)
        return 0;
    if (kinCount <= armyCount)
        return 1;
    return 2;
}

VA(0x004a76c0, 0x75)
DC_ADDRESS(0x097228, 0x13c)
MAC_ADDRESS(0x0b4530, 0x70)
OD_ADDRESS(0x521670, 0x7a)
DC_LOC(3847, 12)
int advManager::get_force_modifier(float strength_ratio)
{
    if (strength_ratio >= 7.0)
        return 11;
    if (strength_ratio >= 1.0)
        return static_cast<int>(strength_ratio * 2 - 2);
    if (strength_ratio > 0.5)
        return -1;
    if (strength_ratio > 0.333)
        return -2;
    return -3;
}

// The Easy-difficulty bonus is the reason `setup.difficulty` is read at
// all: on difficulty 0 a HUMAN player's diplomacy counts one grade
// higher, capped at expert.
VA(0x004a7740, 0x27E)
DC_ADDRESS(0x097364, 0x23c)
MAC_ADDRESS(0x0b45a0, 0x2e4)
OD_ADDRESS(0x521710, 0x2aa)
DC_LOC(3868, 74)
void advManager::DoWanderingMonsterResult(NewmapCell* cell,
                                          hero* current_hero, type_point point,
                                          bool human_player)
{
    TCreatureType iMonType;
    iMonType = TCreatureType(cell->objectIndex);
    int iNumTroops = cell->monster_info.qty;
    float strengthRatio;
    int disposition = cell->monster_info.disposition;
    long heroStrength;
    long monsterStrength;
    short like_modifier;
    short diplomacy;
    short forceModifier;
    bool wantToFight = true;

    if (cell->IsCustomized()) {
        MonsterData* customMonster =
            &map->CustomMonsterList[cell->monster_info.index];
        if (human_player && customMonster->Message.length() > 0)
            NormalDialog(customMonster->Message.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }

    heroStrength = AI_approximate_strength(current_hero);
    monsterStrength = iNumTroops * akCreatureTypeTraits[iMonType].AI_value;
    strengthRatio = static_cast<float>(heroStrength) / monsterStrength;
    like_modifier = get_like_modifier(current_hero, iMonType);
    diplomacy = current_hero->SSLevel[eSecSkillDiplomacy];
    forceModifier = get_force_modifier(strengthRatio);

    // DC 0x97466 retains min(int,int).
    if (!gpGame->sSetup.difficulty && human_player)
        diplomacy = min(diplomacy + 1, 3);

    if (disposition > forceModifier + diplomacy + like_modifier) {
        monsters_fight(current_hero, cell, point, human_player);
        return;
    }

    wantToFight = disposition == forceModifier + diplomacy + like_modifier;
    if (disposition <= diplomacy + like_modifier + 1) {
        if (monsters_join(current_hero, cell, point, wantToFight,
                          human_player)) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                    current_hero, point))
                CheckEndGame(0);
            return;
        }
    } else if (disposition <= diplomacy * 2 + like_modifier + 1) {
        if (monsters_sell_out(current_hero, cell, point, wantToFight,
                              human_player)) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                    current_hero, point))
                CheckEndGame(0);
            return;
        }
    }

    if (wantToFight || cell->monster_info.never_flee)
        monsters_fight(current_hero, cell, point, human_player);
    else
        monsters_flee(current_hero, cell, point, human_player);
}

VA(0x004a79c0, 0x79)
DC_ADDRESS(0x0975a0, 0x88)
MAC_ADDRESS(0x0b4884, 0xd0)
OD_ADDRESS(0x521a70, 0xa2)
DC_LOC(3948, 15)
void advManager::DoEventWanderingMonster(NewmapCell* cell, hero* current_hero,
                                         type_point point, bool human_player)
{
    monAttackObjIndex = cell->object_type_index;
    monAttackSpriteIndex = cell->objectIndex;
    monAttackFlip = current_hero->mapX < point.x;
    CompleteDraw(false);
    UpdateScreen(0, 0);
    DoWanderingMonsterResult(cell, current_hero, point, human_player);
    monAttackObjIndex = -1;
    monAttackSpriteIndex = -1;
}

// A human picks from a two-picture dialog (iMBType 10, the primary-skill
// pictures 0x1f and 0x20 with +1 each) and the reply is SWITCHED over
// three values with the decrement idiom; a cancel leaves the school
// untouched and unpaid. The AI instead asks whether 1000 gold is worth
// one level's experience increment, and then trains whichever of its two
// clamped skills is lower - ties go to Attack.
VA(0x004a7a40, 0x1EA)
DC_ADDRESS(0x097628, 0x224)
MAC_ADDRESS(0x0b4954, 0x39c)
OD_ADDRESS(0x521b40, 0x209)
DC_LOC(3970, 63)
void advManager::DoEventWarSchool(hero* current_hero, NewmapCell* cell,
                                  bool human_player)
{
    if (current_hero->WarSchoolFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    gpGame->SetInfoFlag(WarSchoolInfo, giCurPlayer);
    if (gpCurPlayer->resources[GOLD] < 1000) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_NO_GOLD],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    int whichStat = 0;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_CHOOSE],
                     NORMAL_DIALOG_CHOOSE_OPTIONAL, -1, -1,
                     RES_PRIMARY_SKILL_ATTACK, 1, RES_PRIMARY_SKILL_DEFENSE, 1,
                     -1, 0, -1, 0);
        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CANCEL:
            return;
        case DIALOG_RETURN_CHOICE_1:
            whichStat = 0;
            break;
        case DIALOG_RETURN_CHOICE_2:
            whichStat = 1;
            break;
        }
    } else {
        int experience = current_hero->GetExperienceIncrement();
        if (AI_choose_resource_or_experience(current_hero, GOLD, 1000,
                                             experience))
            return;
        if (current_hero->GetPrimarySkill(whichStat)
            > current_hero->GetPrimarySkill(ePriSkillDefense))
            whichStat = 1;
    }

    current_hero->AdjustPrimarySkill(whichStat, 1);
    current_hero->WarSchoolFlags |= 1 << cell->extraInfo;
    gpCurPlayer->resources[GOLD] -= 1000;
}

// The two guards on the AI arm are what the prompt replaces: it declines
// tombs its own team has already opened (the inlined PlayerKnowsCell over
// the eight-bit visited lane) and tombs it could not carry the artifact
// out of (a full 64-slot backpack). The human arm asks instead, and reads
// the answer back out of heroWindowManager::dialogReturn.
VA(0x004a7c30, 0x1A1)
DC_ADDRESS(0x09784c, 0x250)
MAC_ADDRESS(0x0b4cf0, 0x274)
OD_ADDRESS(0x521dd0, 0x1e9)
DC_LOC(4039, 45)
void advManager::do_event_warrior_tomb(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (human_player) {
        NormalDialog(
            (*AdventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_PROMPT],
            NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    } else if (cell->PlayerKnowsCell(giCurPlayer)
               || current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
        return;
    }

    if (cell->tomb_is_full() && current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        type_artifact artifact(cell->get_tomb_artifact());
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_ARTIFACT_FORMAT],
                    akArtifactTraits[artifact.type].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT,
                         artifact.type, -1, 0, -1, 0, -1, 0);
        }
        current_hero->GiveArtifact(artifact, 1, true);
        if (!human_player)
            AI_equip_artifacts(current_hero);
        cell->empty_tomb();
    } else {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, RES_BAD_MORALE, 0,
                RES_BAD_MORALE, 0, -1, 0, RES_BAD_MORALE, 0);
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (!(current_hero->flags & hero::HERO_FLAG_VISITED_WARRIOR_TOMB)) {
        current_hero->flags |= hero::HERO_FLAG_VISITED_WARRIOR_TOMB;
        current_hero->moraleBonus -= 3;
    }
}

VA(0x004a7de0, 0xB1)
DC_ADDRESS(0x097a9c, 0xde)
MAC_ADDRESS(0x0b4f64, 0x128)
OD_ADDRESS(0x5220d0, 0xcd)
DC_LOC(4090, 20)
void advManager::do_event_water_wheel(hero* current_hero, NewmapCell* cell,
                                   bool human_player)
{
    int gold = cell->get_wheel_gold();

    cell->SetCellVisited(current_hero->playerOwner);
    if (gold == 0) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WATER_WHEEL_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WATER_WHEEL_GOLD],
                NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, gold, -1, 0, -1, 0, -1, 0);
        }
        current_hero->GiveResource(GOLD, gold);
        cell->set_wheel_gold(0);
    }
}

// The eight-iteration teamInfo scan in the middle is game::SetInfoFlag
// (Game.h:917) inlined; flag index 27 is WateringHoleInfo
// (globalInfoFlags[27]).
VA(0x004a7ea0, 0x111)
DC_ADDRESS(0x097b7c, 0x130)
MAC_ADDRESS(0x0b508c, 0x24c)
OD_ADDRESS(0x522210, 0x11d)
DC_LOC(4116, 22)
void advManager::do_event_watering_hole(hero* current_hero, NewmapCell* cell,
                                     bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_WATERING_HOLE) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WATERING_HOLE_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WATERING_HOLE],
                     NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    gpGame->SetInfoFlag(WateringHoleInfo, giCurPlayer);
    current_hero->flags |= hero::HERO_FLAG_VISITED_WATERING_HOLE;
    current_hero->moraleBonus++;
    current_hero->maxMobility += 400;
    current_hero->currMobility += 400;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

VA(0x004a7fc0, 0xBD)
DC_ADDRESS(0x097cac, 0x11a)
MAC_ADDRESS(0x0b52d8, 0x140)
OD_ADDRESS(0x522380, 0xe2)
DC_LOC(4144, 20)
void advManager::do_event_windmill(hero* current_hero, NewmapCell* cell,
                                 bool human_player)
{
    short amount = cell->get_windmill_amount();
    EGameResource resource = cell->get_windmill_resource();

    cell->SetCellVisited(current_hero->playerOwner);
    if (amount == 0) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WINDMILL_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    } else {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WINDMILL_RESOURCE],
                NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0, -1, 0,
                -1, 0);
        current_hero->GiveResource(resource, amount);
        cell->set_windmill(resource, 0);
    }
}

VA(0x004a8080, 0x1A5)
DC_ADDRESS(0x097dc8, 0x1da)
MAC_ADDRESS(0x0b5418, 0x334)
OD_ADDRESS(0x522530, 0x1dd)
DC_LOC(4170, 31)
void advManager::do_event_witch_hut(hero* current_hero, NewmapCell* cell,
                                 bool human_player)
{
    // Guard clauses keep all four dialogs, with getSecondarySkill and getText
    // retained.
    int skill = cell->get_witch_skill();

    cell->SetCellVisited(current_hero->playerOwner);
    gpGame->SetInfoFlag(WitchHutInfo, giCurPlayer);
    if (skill == -1) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WITCH_HUT_NO_SKILL],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (current_hero->SSLevel[skill]) {
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[
                        ADV_EVENT_TEXT_WITCH_HUT_KNOWN_FORMAT],
                    akSSkillTraits[skill].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        return;
    }
    if (current_hero->numSSs >= kNumSecSkillsPerHero) {
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[
                        ADV_EVENT_TEXT_WITCH_HUT_FULL_FORMAT],
                    akSSkillTraits[skill].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        return;
    }
    if (human_player) {
        sprintf(gText,
                (*AdventureEventText)[
                    ADV_EVENT_TEXT_WITCH_HUT_LEARN_FORMAT],
                akSSkillTraits[skill].m_name);
        // The picture extra is the icon slot: three mastery frames per
        // skill, the basic one being 3*skill + 3.
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_SECONDARY_SKILL, skill * 3 + 3, -1, 0, -1, 0, -1, 0);
    }
    current_hero->GiveSS(skill, 1);
    return;
}

VA(0x004a8230, 0x154)
DC_ADDRESS(0x097fa4, 0x142)
MAC_ADDRESS(0x0b574c, 0x1a8)
OD_ADDRESS(0x522790, 0x121)
DC_LOC(4207, 31)
void advManager::do_event_lith_one_way(hero* current_hero, NewmapCell* cell,
                                   bool human_player)
{
    type_point exit_point;
    if (!gpGame->get_random_lith_exit(cell->objectIndex, exit_point))
        return;

    NewmapCell* exitCell = gpGame->get_cell(exit_point);
    if (exitCell->type == HERO) {
        if (gbRemoteOn) {
            CSetVisibilityMsg msg(exit_point, giCurPlayer, 1);
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL,
                               false, true);
        }
        gpGame->SetVisibility(exit_point.x, exit_point.y, exit_point.z,
                              giCurPlayer, 1, false);
        do_event_hero(current_hero, exitCell, exit_point, human_player);
        if (current_hero->playerOwner < 0)
            return;
    }

    StopCursor(true);
    TeleportTo(current_hero, exit_point,
               DATA_COMPGEN(0x0067775c, teleportOutSampleName,
                            "telptout.wav"),
               false, true, false);
}

VA(0x004a8390, 0x155)
DC_ADDRESS(0x0980e8, 0x102)
MAC_ADDRESS(0x0b58f4, 0x1b0)
OD_ADDRESS(0x522960, 0x12a)
DC_LOC(4244, 32)
void advManager::do_event_lith_two_way(hero* current_hero, NewmapCell* cell,
                                   bool human_player)
{
    type_point exit_point;
    if (!gpGame->get_random_lith(cell->objectIndex, cell->extraInfo, exit_point))
        return;

    NewmapCell* exitCell = gpGame->get_cell(exit_point);
    if (exitCell->type == HERO) {
        if (gbRemoteOn) {
            CSetVisibilityMsg msg(exit_point, giCurPlayer, 1);
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL,
                               false, true);
        }
        gpGame->SetVisibility(exit_point.x, exit_point.y, exit_point.z,
                              giCurPlayer, 1, false);
        do_event_hero(current_hero, exitCell, exit_point, human_player);
        if (current_hero->playerOwner < 0)
            return;
    }

    StopCursor(true);
    gpAdvManager->TeleportTo(current_hero, exit_point, "telptout.wav", false, true, false);
}

DC_ADDRESS(0x0981ec, 0x60)
MAC_ADDRESS(0x0b5aa4, 0x80)
DC_LOC(4282, 13)
void advManager::do_event_whirlpool(hero* current_hero,
                                    NewmapCell* cell,
                                    bool human_player)
{
    type_point exit_point;
    if (!gpGame->get_random_whirlpool(cell->extraInfo, exit_point))
        return;
    StopCursor(true);
    gpAdvManager->TeleportTo(current_hero, exit_point, NULL, false, true, false);
}

// game::get_underground_gate_exit's "no exit" point: every coordinate 0xff.
static const int kNoGateExit = 0xff;

// The adventure map's object dispatcher: a
// 94-arm jump-table switch over cell->type, biased by 2 and indexed
// through a 214-entry byte table.  Fifty-six arms are a single call to a
// handler this file already carries; the rest are the handlers the retail
// branch folded into the dispatcher itself.  Case order IS layout order - the 0xd4/0xd5/
// 0xd7 retail additions sit between DRAGON_CITY and EYE_OF_MAGI, and the
// whirlpool between the two monolith arms - and the five EH states run
// 0..4 in exactly that order: sacrifice window, hill fort window, thieves
// guild new, university window, war factory new.
// The thirteen Dreamcast event-handler and game-accessor calls,
// NewfullMap::cell in the eye sweep and the AI-first university statement
// order are source facts: the handlers above and the Game.h views
// keep those boundaries while VC6 folds them into this row. SetInfoFlag keeps
// its attested GetTeam call; GetTeam keeps only its attested inline
// declaration (forcing it inline changes its own exact COMDAT). The
// whirlpool arm names gpAdvManager as its receiver, and the obelisk arm makes
// the dossier's single direct update.
// Retail calls the five ordinary handlers with retained bodies (Campfire,
// DefenseTower, Garden, MercenaryCamp, PowerSchool) because C1XX does not save
// their bodies for /Ob2: the save cliff lies between cost 174 (saved) and 176
// (flags 0x2a, never a candidate). The Dreamcast scopes give the four
// primary-skill visitors an else branch and a braced else-dialog (two
// coincident scopes; 176). Campfire braces only its closing call (DC 1369);
// ExtraInfoUnion::GetCampfireResource's DC EGameResource return supplies the
// rest.
VA(0x004a84f0, 0x2542)
DC_ADDRESS(0x09824c, 0x1870)
MAC_ADDRESS(0x0b5b24, 0x1f6c)  // anchor-callee cell->type jump table + ret 0x10=p5 (note above)
DC_LOC(4302, 839)
void advManager::DispatchEvent(hero* current_hero, NewmapCell* cell, type_point point, bool human_player)
{
    int event = cell->type;
    // Dead in retail (never read; SoD 3.1 /Od 0x522b8d, unconfirmed in Complete):
    int z = current_hero->mapZ;
    MobilizeCurrHero(1, false, false);

    switch (event) {
    case ALTAR_OF_SACRIFICE:
        if (!human_player)
            break;
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        {
            type_sacrifice_window sacrifice_window(
                current_hero, gpGame->GetLocalPlayerGamePos());
            sacrifice_window.CenterWindow(-1, -1);
            sacrifice_window.DoModal(false);
            Reseed(0, 0);
        }
        gpGame->SetInfoFlag(const_sacrifice_info, giCurPlayer);
        break;
    case ANCHOR_POINT:
        DoEventAnchor(current_hero, human_player);
        break;
    case ARENA:
        DoEventArena(current_hero, cell, human_player);
        break;
    case ARTIFACT:
        DoEventArtifact(current_hero, cell, point, human_player);
        break;
    case BLACK_BOX:
        DoEventBlackBox(current_hero, cell, point, human_player);
        break;
    case BLACK_MARKET:
        if (!human_player) {
            AI_visit_black_market(current_hero,
                                  &gpGame->BlackMarkets[cell->extraInfo]);
            break;
        }
        DoBlackMarket(current_hero,
                      gpGame->BlackMarkets[cell->extraInfo].artifacts);
        break;
    case BOAT:
        DoEventBoat(current_hero, cell);
        break;
    case BORDER_GUARD:
        DoEventBorderGuard(point, cell, human_player);
        break;
    case BORDER_TENT:
        DoEventBorderTent(cell, human_player);
        break;
    case BUOY:
        DoEventBouy(current_hero, cell, human_player);
        break;
    case CAMPFIRE:
        DoEventCampfire(current_hero, cell, point, human_player);
        break;
    case CARTOGRAPHER:
        if (!human_player)
            break;
        if (gpGame->cartographerFlags[cell->objectIndex]
            & giCurPlayerBit) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_CARTOGRAPHER_VISITED],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else if (gpCurPlayer->resources[GOLD] < 1000) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_CARTOGRAPHER_NO_GOLD],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            switch (cell->objectIndex) {
            case CARTOGRAPHER_WATER:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_WATER],
                             2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case CARTOGRAPHER_LAND:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_LAND],
                             2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case CARTOGRAPHER_UNDERGROUND:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_UNDERGROUND],
                             2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                gpCurPlayer->resources[GOLD] += -1000;
                gpGame->MakeTerrainVisible(
                    giCurPlayer,
                    gpGame->cartographerMask[cell->objectIndex]);
                gpGame->cartographerFlags[cell->objectIndex]
                    |= giCurPlayerBit;
                CompleteDraw(false);
                UpdateScreen(0, 0);
            }
        }
        break;
    case CLOVER_FIELD:
        DoEventCloverField(current_hero, cell, human_player);
        break;
    case COVER_OF_DARKNESS:
        DoEventCoverOfDarkness(cell, point, human_player);
        break;
    case CREATURE_BANK:
        DoEventCreatureBank(current_hero, cell, point, human_player);
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
        DoEventCreatureGenerator(current_hero, cell, point, human_player);
        break;
    case DEAD_GUY:
        DoEventSkeleton(current_hero, cell, human_player);
        break;
    case DEFENSE_TOWER:
        DoEventDefenseTower(current_hero, cell, human_player);
        break;
    case DERELICT_SHIP:
        do_event_undead_lair(current_hero, cell,
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_DERELICT_SHIP_PROMPT],
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_DERELICT_SHIP_EMPTY],
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_DERELICT_SHIP_TREASURE],
                             0x800, point);
        break;
    case DRAGON_CITY:
        do_event_dragon_city(current_hero, cell, point, human_player);
        break;
    case BORDER_GATE:
        doEventBorderGate(point, cell, human_player);
        break;
    case FREELANCERS_GUILD:
        if (!human_player)
            break;
        doFreelancersGuild(current_hero);
        break;
    case QUEST_GUARD: {
        type_quest_guard& questGuard = map->m_questGuardList[cell->extraInfo];
        questGuard.do_event(current_hero, human_player, cell, point);
        break;
    }
    case EYE_OF_MAGI:
        if (!human_player)
            break;
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_EYE_OF_MAGI],
                     1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case FAERIE_RING:
        DoEventFaerieRing(current_hero, cell, human_player);
        break;
    case FLOTSAM:
        DoEventFlotsam(current_hero, cell, point, human_player);
        break;
    case FOUNTAIN_OF_FORTUNE:
        DoEventFountain(current_hero, cell, human_player);
        break;
    case FOUNTAIN_OF_YOUTH:
        DoEventFountainOfYouth(current_hero, cell, human_player);
        break;
    case GARDEN_OF_REVELATION:
        DoEventGarden(current_hero, cell, human_player);
        break;
    case GARRISON: {
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        garrison* thisGarrison = gpGame->GetGarrison(cell->extraInfo);
        armyGroup* ag = &thisGarrison->garrisonArmy;
        if (!gpGame->OnSameTeam(thisGarrison->playerOwner,
                                giCurPlayer)) {
            if (ag->HasCreatures()) {
                if (DoCombat(point, current_hero, &current_hero->heroArmy,
                             thisGarrison->playerOwner, NULL, NULL,
                             ag, -1, true, false))
                    break;
            }
            gpGame->ClaimGarrison(cell->extraInfo, giCurPlayer);
            current_hero->CheckLevel();
        }
        if (!human_player)
            AI_enter_garrison(current_hero, thisGarrison);
        else
            DoEventGarrison(current_hero, thisGarrison);
        break;
    }
    case HERO:
        do_event_hero(current_hero, cell, point, human_player);
        break;
    case HILL_FORT:
        if (!human_player) {
            AI_visit_hill_fort(current_hero);
        } else {
            gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
            gpMouseManager->ShowPointer(true);
            THillFortWindow hill_fort_window;
            hill_fort_window.CenterWindow(-1, -1);
            hill_fort_window.DoModal();
        }
        gpGame->SetInfoFlag(HillFortInfo, giCurPlayer);
        break;
    case HUT_OF_MAGI: {
        int x;
        int y;
        NewmapCell* eyeCell;
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_HUT_OF_MAGI],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gbRemoteOn && pDPlay
            && giCurPlayer == gpGame->GetLocalPlayerGamePos()) {
            CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
            if (handler)
                handler->SetInPopup(false);
        }
        type_point savedOrigin = map_origin;
        DemobilizeCurrHero(false, true);
        for (int zEye = 0; zEye < gpGame->GetNumMapLevels(); zEye++) {
            for (x = 0; x < MAP_WIDTH; x++) {
                for (y = 0; y < MAP_HEIGHT; y++) {
                    eyeCell = gpGame->worldMap.cell(x, y, zEye);
                    if (eyeCell->type == EYE_OF_MAGI
                        && eyeCell->is_trigger) {
                        gpGame->SetVisibility(x, y, zEye, giCurPlayer,
                                              10, false);
                        if (human_player) {
                            map_origin.x = x - 9;
                            map_origin.y = y - 8;
                            map_origin.z = zEye;
                            CompleteDraw(false);
                            UpdateRadar(true, true, false, false, false);
                            UpdateScreen(0, 0);
                            GameTime::DelayTil(GameTime::Get() + 2000);
                        }
                    }
                }
            }
        }
        map_origin = savedOrigin;
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen(0, 0);
        }
        break;
    }
    case IDOL_OF_FORTUNE:
        DoEventIdol(current_hero, cell, human_player);
        break;
    case LEAN_TO:
        DoEventLeanTo(current_hero, cell, human_player);
        break;
    case LIBRARY:
        DoEventLibrary(current_hero, cell, human_player);
        break;
    case LIGHTHOUSE:
        DoEventLighthouse(cell, human_player);
        break;
    case LITH_ONEWAY_ENTRANCE:
        do_event_lith_one_way(current_hero, cell, human_player);
        break;
    case LITH_ONEWAY_EXIT:
        if (!human_player)
            break;
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_LITH_ONEWAY_EXIT_BLOCKED],
                     1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case LITH_TWOWAY:
        do_event_lith_two_way(current_hero, cell, human_player);
        break;
    case WHIRLPOOL:
        DoWhirlpool(current_hero);
        do_event_whirlpool(current_hero, cell, human_player);
        break;
    case MAGIC_SCHOOL:
        DoEventMagicSchool(current_hero, cell, point, human_player);
        break;
    case MAGIC_SPRING:
        DoEventMagicSpring(current_hero, cell, human_player);
        break;
    case MAGIC_WELL:
        DoEventMagicWell(current_hero, cell, human_player);
        break;
    case MERC_CAMP:
        DoEventMercenaryCamp(current_hero, cell, human_player);
        break;
    case MERMAID:
        DoEventMermaid(current_hero, cell, human_player);
        break;
    case MINE:
        DoEventMine(cell, current_hero, point, human_player);
        break;
    case MONSTER:
        DoEventWanderingMonster(cell, current_hero, point, human_player);
        break;
    case MYSTICAL_GARDEN:
        DoEventMysticalGarden(current_hero, cell, human_player);
        break;
    case OASIS:
        DoEventOasis(current_hero, cell, human_player);
        break;
    case OBELISK:
        if (!(gpGame->obeliskPool[cell->extraInfo] & giCurPlayerBit)) {
            gpGame->obeliskPool[cell->extraInfo]
                |= gpGame->GetTeamMask(giCurPlayer);
            if (human_player) {
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_OBELISK],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ViewPuzzle();
            } else {
                ComputeUALoc(current_hero->playerOwner);
            }
        } else if (human_player) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_OBELISK_VISITED],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;
    case OBSERVATORY:
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_OBSERVATORY],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gbRemoteOn) {
            CSetVisibilityMsg msg(point, giCurPlayer, 20);
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              giCurPlayer, 20, false);
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen(0, 0);
        }
        break;
    case PILLAR_OF_FIRE:
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_PILLAR_OF_FIRE],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gbRemoteOn) {
            CSetVisibilityMsg msg(point, giCurPlayer, 20);
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              giCurPlayer, 20, false);
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen(0, 0);
        }
        break;
    case OCEAN_BOTTLE:
        if (!human_player)
            break;
        if (cell->extraInfo != -1) {
            if (gpGame->signPool[cell->extraInfo].hasText) {
                NormalDialog(gpGame->signPool[cell->extraInfo].signText.c_str(),
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                NormalDialog(cRandomSignText[point.x % 25],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            }
            EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        }
        break;
    case POWER_SCHOOL:
        DoEventPowerSchool(current_hero, cell, human_player);
        break;
    case PRISON:
        DoEventPrison(current_hero, cell, point, human_player);
        break;
    case PYRAMID:
        do_event_pyramid(current_hero, cell, point, human_player);
        break;
    case RALLY_FLAG:
        DoEventRallyFlag(current_hero, cell, human_player);
        break;
    case REFUGEE_CAMP:
        DoEventRefugeeCamp(current_hero, cell, human_player);
        break;
    case RESOURCE:
        DoEventResource(cell, current_hero, point, human_player);
        break;
    case SANCTUARY:
        if (!human_player)
            break;
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_SANCTUARY],
                     1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case SCHOLAR:
        DoEventScholar(current_hero, cell, point, human_player);
        break;
    case SEA_CHEST:
        DoEventSeaChest(current_hero, cell, point, human_player);
        break;
    case SEER: {
        TSeerHut& seerHut = map->SeerHutList[cell->extraInfo];
        seerHut.DoSeerEvent(current_hero, human_player);
        break;
    }
    case SEPULCHER:
        do_event_undead_lair(current_hero, cell,
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SEPULCHER_PROMPT],
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SEPULCHER_EMPTY],
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SEPULCHER_TREASURE],
                             0x400, point);
        break;
    case SHIPWRECK:
        do_event_undead_lair(current_hero, cell,
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_PROMPT],
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_EMPTY],
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_TREASURE],
                             0x200, point);
        break;
    case SHIPWRECK_SURVIVOR:
        DoEventSurvivor(current_hero, cell, point, human_player);
        break;
    case SHIPYARD:
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        DoEventShipyard(cell, point, human_player);
        break;
    case SHRINE1:
        DoEventShrine(current_hero, cell,
                      (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE1_PREFIX],
                      Shrine1Info, human_player);
        break;
    case SHRINE2:
        DoEventShrine(current_hero, cell,
                      (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE2_PREFIX],
                      Shrine2Info, human_player);
        break;
    case SHRINE3:
        DoEventShrine(current_hero, cell,
                      (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE3_PREFIX],
                      Shrine3Info, human_player);
        break;
    case SIGN:
        if (!human_player)
            break;
        if (cell->extraInfo != -1) {
            if (gpGame->signPool[cell->extraInfo].hasText) {
                NormalDialog(gpGame->signPool[cell->extraInfo].signText.c_str(),
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                NormalDialog(cRandomSignText[point.x % 25],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            }
        }
        break;
    case SIREN:
        DoEventSiren(current_hero, cell, human_player);
        break;
    case SPELL_SCROLL:
        DoEventSpellScroll(current_hero, cell, point, human_player);
        break;
    case STABLES:
        DoEventStables(current_hero, cell, human_player);
        break;
    case TAVERN:
        if (!human_player)
            break;
        if (current_hero->get_location() == point)
            break;
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        DoMapTavern(point);
        advWindow->UpdateHeroLocators(-1, true, true);
        break;
    case TEMPLE:
        DoEventTemple(current_hero, cell, human_player);
        break;
    case THIEVES_DEN: {
        if (!human_player)
            break;
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_THIEVES_DEN],
                     1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        TThievesGuildWindow* guildWindow =
            new TThievesGuildWindow(99);
        if (!guildWindow)
            MemError();
        guildWindow->DoModal(false);
        delete guildWindow;
        RedrawAdvScreen(true, false);
        break;
    }
    case TOWN:
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        TownEvent(cell, point, human_player);
        break;
    case TRADING_POST:
        if (!human_player)
            break;
        DoTradingPost();
        break;
    case TRAINING_GROUNDS:
        DoEventTrainingGrounds(current_hero, cell, human_player);
        break;
    case TREASURE_CHEST:
        DoEventTreasure(current_hero, cell, point, human_player);
        break;
    case TREE_OF_KNOWLEDGE:
        DoEventTreeOfKnowledge(current_hero, cell,
                               human_player);
        break;
    case UNDERGROUND_GATE: {
        type_point exit_point = gpGame->get_underground_gate_exit(cell);
        if (exit_point.x == kNoGateExit) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_SUBTERRANEAN_BLOCKED],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        }
        NewmapCell* exitCell = gpGame->get_cell(exit_point);
        if (exitCell->type == HERO) {
            if (gbRemoteOn) {
                CSetVisibilityMsg msg(exit_point, giCurPlayer, 1);
                TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
            }
            gpGame->SetVisibility(exit_point.x, exit_point.y, exit_point.z,
                                  giCurPlayer, 1, false);
            do_event_hero(current_hero, exitCell, exit_point, human_player);
            if (current_hero->playerOwner < 0)
                break;
        }
        if (exitCell->type == UNDERGROUND_GATE)
            gpAdvManager->TeleportTo(current_hero, exit_point, NULL, false, true, false);
        break;
    }
    case UNIVERSITY:
        if (!human_player || gbGoSolo) {
            AI_visit_university(current_hero,
                                cell->get_university());
            break;
        }
        gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        {
            type_university_window university_window(
                current_hero, cell->get_university(), false);
            university_window.CenterWindow(-1, -1);
            university_window.DoModal(false);
        }
        gpGame->SetInfoFlag(UniversityInfo, giCurPlayer);
        break;
    case WAGON:
        DoEventWagon(current_hero, cell, human_player);
        break;
    case WAR_MACHINE_FACTORY:
        if (!human_player) {
            AI_visit_war_factory(current_hero);
            break;
        }
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_WAR_MACHINE_FACTORY_PROMPT],
                     2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            short num = 4000;
            recruitUnit* unitRecruiter = new recruitUnit(
                current_hero, eCreatureBallista, &num,
                eCreatureFirstAidTent, &num,
                eCreatureAmmoCart, &num, eCreatureNone, NULL);
            if (!unitRecruiter)
                MemError();
            gpExec->DoDialog(unitRecruiter);
            delete unitRecruiter;
        }
        break;
    case WAR_SCHOOL:
        DoEventWarSchool(current_hero, cell, human_player);
        break;
    case WARRIOR_TOMB:
        do_event_warrior_tomb(current_hero, cell, human_player);
        break;
    case WATER_WHEEL:
        do_event_water_wheel(current_hero, cell, human_player);
        break;
    case WATERING_HOLE:
        do_event_watering_hole(current_hero, cell, human_player);
        break;
    case WINDMILL:
        do_event_windmill(current_hero, cell, human_player);
        break;
    case WITCH_HUT:
        do_event_witch_hut(current_hero, cell, human_player);
        break;
    }
}

VA_COMPGEN(0x004aaa40, 0x5C, IMPLICIT_DTOR, type_university_window)
MAC_COMPGEN_ADDRESS(0x0b7a90, 0x98, IMPLICIT_DTOR, type_university_window)  // dc 0x9ce08

VA(0x004aaaa0, 0x110)
DC_ADDRESS(0x099abc, 0xf0)
MAC_ADDRESS(0x0b7b28, 0x194)
OD_ADDRESS(0x525030, 0x131)
DC_LOC(5146, 30)
void advManager::DoEvent(NewmapCell* eventCell, type_point point)
{
    hero* thisHero = gpGame->GetCurrHero();

    Reseed(0, 0);
    EventSound(eventCell);
    DispatchEvent(thisHero, eventCell, point, true);

    UpdateRadar(true, true, false, false, false);
    advWindow->UpdateHeroLocators(-1, true, false);
    advWindow->UpdateTownLocators(-1, true, false);
    advWindow->UpdateQuestLogButton(true);
    advWindow->UpdateSpellButton(thisHero);
    advWindow->UpdateSleepButton(thisHero);
    UpdBottomView(true, true, true);
    advWindow->UpdateResourceDisplay(true, true);

    if (!gpSoundManager->MP3Playing)
        gpSoundManager->ResumeStream();
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(0);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);
}

// The double loop walks the object's bounding box from its anchor
// BACKWARDS (the anchor is the bottom-right cell), and every cell that
// falls off the map is skipped rather than clamped. Inside, the cell's
// own four-byte object list is searched for this object's index and the
// hit is spliced out with vector::erase.

// The 0x18-byte CMCEraseObject goes out through SendMapChange, and the
// final SetEnvironmentOrigin re-centres on the radar origin offset by the
// adventure viewport's own (9, 8) - advManager::HERO_VIEW_TILE_X/Y, the
// pair type_cell_adjuster::get_trigger_cell tests its view cell against.
VA(0x004aabb0, 0x239)
DC_ADDRESS(0x099bac, 0x1ea)
MAC_ADDRESS(0x0b7cbc, 0x230)
OD_ADDRESS(0x5251b0, 0x1f6)
DC_LOC(5179, 59)
void advManager::EraseObj(NewmapCell* thisCell, type_point point,
                          bool record)
{
    int objectToErase = thisCell->object_type_index;
    if (objectToErase == -1)
        return;
    if (objectToErase < 0 || objectToErase >= map->Objects.size())
        return;

    CObject* object = &map->Objects[objectToErase];
    CObjectType* ObjType = &map->ObjectTypes[object->TypeID];

    if (record)
        gpGame->record_erase_object(thisCell, point);

    for (int iy = 0; iy < ObjType->Height; iy++) {
        if (object->y - iy < 0 || object->y - iy >= MAP_HEIGHT)
            continue;
        for (int Horiz = 0; Horiz < ObjType->Width; Horiz++) {
            if (object->x - Horiz < 0 || object->x - Horiz >= MAP_WIDTH)
                continue;
            NewmapCell* cell = map->cell(object->x - Horiz,
                                             object->y - iy, object->z);
            for (NewmapCell::TObjectCell* entry = cell->ObjectCellList.begin();
                 entry != cell->ObjectCellList.end(); entry++) {
                if (entry->ObjectIndex == objectToErase) {
                    cell->ObjectCellList.erase(entry);
                    break;
                }
            }
            map->CalculateCellExtra(*cell, false);
        }
    }

    thisCell->extraInfo = -1;
    gpGame->SetupAdjacentMons();

    SendMapChange(&CMCEraseObject(point));

    SetEnvironmentOrigin(get_map_center(), 1);
}

VA(0x004aadf0, 0x1DC)
DC_ADDRESS(0x099d98, 0x118)
MAC_ADDRESS(0x0b7eec, 0x164)
OD_ADDRESS(0x525480, 0x16c)
DC_LOC(5240, 18)
void advManager::HeroSwap(hero* leftHero, hero* rightHero)
{
    swapManager* manager = new swapManager(leftHero, rightHero);
    if (!manager)
        MemError();

    if (gbRemoteOn
        && gpCurPlayer->IsLocalHuman()
        && gpGame->IsHuman(rightHero->playerOwner)
        && rightHero->playerOwner != leftHero->playerOwner)
    {
        CTradeRequestMsg msg(leftHero, rightHero);
        TransmitRemoteData(&msg, rightHero->playerOwner, true, true);
    }

    gpExec->DoDialog(manager);
    delete manager;
    RedrawAdvScreen(true, false);
}

VA(0x004aafd0, 0x431)
DC_ADDRESS(0x099eb0, 0x3d8)
MAC_ADDRESS(0x0b80c4, 0x4e4)
DC_LOC(5264, 121)
void advManager::TownEvent(NewmapCell* cell, type_point point,
                           bool human_player)
{
    int winner;
    int townId = gpGame->GetTownId(point.x, point.y, point.z);
    town* thisTown = gpGame->GetTown(townId);
    hero* currentHero = gpGame->GetCurrHero();
    hero* defender;
    int current_owner = thisTown->playerOwner;

    DemobilizeCurrHero(false, true);

    if (gpGame->OnSameTeam(thisTown->playerOwner, giCurPlayer)) {
        if (thisTown->playerOwner == giCurPlayer
                && gpGame->sMapHeader.m_victoryCondition
                       .CheckForArtifactTransportWin(currentHero, point))
        {
            CheckEndGame(0);
            return;
        }
        if (human_player)
            thisTown->View(0);
        else
            AI_enter_town(currentHero, thisTown);
    } else if (thisTown->get_army().HasCreatures()
               || (thisTown->occupyingHero >= 0
                   && thisTown->occupyingHero != currentHero->id)) {
        armyGroup* enemy_army = NULL;

        if (thisTown->occupyingHero >= 0) {
            defender = gpGame->GetHero(thisTown->occupyingHero);
            if (thisTown->garrisonHero >= 0) {
                winner = DoCombat(point, currentHero, &currentHero->heroArmy,
                                  defender->playerOwner, NULL, defender,
                                  &defender->heroArmy, -1, true, false);
                currentHero->CheckLevel();
                CheckEndGame(0);
                return;
            }
            defender->heroArmy.merge_armies(thisTown->get_army());
            enemy_army = &defender->heroArmy;
        } else {
            if (thisTown->garrisonHero < 0)
                defender = NULL;
            else
                defender = gpGame->GetHero(thisTown->garrisonHero);
            enemy_army = &thisTown->get_army();
        }

        winner = DoCombat(point, currentHero, &currentHero->heroArmy,
                          thisTown->playerOwner, thisTown, defender, enemy_army,
                          -1, true, false);
        if (winner == 0) {
            thisTown->garrisonHero = -1;
            gpGame->ClaimTown(thisTown->id, giCurPlayer, false, true);
            thisTown->destroy_extra_capitol();
            if (gpGame->sMapHeader.m_lossCondition.CheckForDefeatedTownLoss(
                    current_owner, thisTown))
                CheckEndGame(0);
            if (gbGameOver)
                return;
            UpdateRadar(true, true, false, false, false);
            advWindow->UpdateHeroLocators(-1, true, true);
            advWindow->UpdateTownLocators(-1, true, true);
        }
    } else {
        if (thisTown->garrisonHero > -1) {
            hero* garrison = gpGame->GetHero(thisTown->garrisonHero);
            HeroLoses(garrison, -1);
            thisTown->garrisonHero = -1;
        }
        gpGame->ClaimTown(thisTown->id, giCurPlayer, false, true);
        thisTown->destroy_extra_capitol();
        gpGame->sMapHeader.m_lossCondition.CheckForDefeatedTownLoss(current_owner,
                                                                 thisTown);
        CheckEndGame(0);
        if (gbGameOver)
            return;
        UpdateRadar(true, true, false, false, false);
        advWindow->UpdateHeroLocators(-1, true, true);
        advWindow->UpdateTownLocators(-1, true, true);
        if (gpGame->sMapHeader.m_victoryCondition
                .CheckForArtifactTransportWin(currentHero, point))
        {
            CheckEndGame(0);
            return;
        }
        if (human_player)
            thisTown->View(0);
        else
            AI_enter_town(currentHero, thisTown);
    }

    thisTown->GiveSpells(NULL);
    currentHero->CheckLevel();
    gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures();
    gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources();
    CheckEndGame(0);
}

// DC events.cpp:5397 retains game::GetMine; its result is named in the mine
// arm.
VA(0x004ab410, 0x632)
DC_ADDRESS(0x09a288, 0x2a0)
MAC_ADDRESS(0x0b85a8, 0x36c)
OD_ADDRESS(0x525d00, 0x380)
DC_LOC(5390, 172)
void advManager::EventSound(int eventID, int extraInfo)
{
    std::string sample_name;

    switch (eventID) {
    case MINE: {
        mine* currentMine = gpGame->GetMine(extraInfo);
        if (currentMine->m_guards.HasCreatures())
            sample_name = DATA_COMPGEN(0x00677898, mineGuardSampleName,
                                      "mystery.wav");
        else
            sample_name = DATA_COMPGEN(0x00677888, flagMineSampleName,
                                      "flagmine.wav");
        break;
    }
    case FLOTSAM:
    case LEAN_TO:
    case WAGON:
    case WATER_WHEEL:
    case WINDMILL:
        sample_name = DATA_COMPGEN(0x0067787c, genieSampleName, "Genie.wav");
        break;
    case SEPULCHER:
    case WARRIOR_TOMB:
        sample_name = DATA_COMPGEN(0x0067786c, graveyardSampleName, "Graveyard.wav");
        break;
    case ALTAR_OF_SACRIFICE:
    case BLACK_BOX:
    case BLACK_MARKET:
    case DEAD_GUY:
    case OBELISK:
    case PYRAMID:
    case THIEVES_DEN:
        sample_name = DATA_COMPGEN(0x00677860, mysterySampleName, "Mystery.wav");
        break;
    case CREATURE_BANK:
    case DERELICT_SHIP:
    case PRISON:
    case SHIPWRECK:
        sample_name = DATA_COMPGEN(0x00677854, rogueSampleName, "Rogue.wav");
        break;
    case BORDER_GUARD:
    case BORDER_TENT:
    case UNDERGROUND_GATE:
    case BORDER_GATE:
    case QUEST_GUARD:
        sample_name = DATA_COMPGEN(0x00677844, caveHeadSampleName, "Cavehead.wav");
        break;
    case CARTOGRAPHER:
    case COVER_OF_DARKNESS:
    case EYE_OF_MAGI:
    case HUT_OF_MAGI:
    case LIGHTHOUSE:
    case OBSERVATORY:
    case PILLAR_OF_FIRE:
        sample_name = DATA_COMPGEN(0x00677834, lighthouseSampleName, "Lighthouse.wav");
        break;
    case SEA_CHEST:
    case TREASURE_CHEST:
        sample_name = DATA_COMPGEN(0x00677828, chestSampleName, "Chest.wav");
        break;
    case CAMPFIRE:
    case IDOL_OF_FORTUNE:
    case MYSTICAL_GARDEN:
        sample_name = DATA_COMPGEN(0x00677818, experienceSampleName, "Expernce.wav");
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
    case GARRISON:
    case HILL_FORT:
    case REFUGEE_CAMP:
    case WAR_SCHOOL:
        sample_name = DATA_COMPGEN(0x00677808, militarySampleName, "Military.wav");
        break;
    case ARENA:
    case DEFENSE_TOWER:
    case MERC_CAMP:
        sample_name = DATA_COMPGEN(0x006777fc, nomadSampleName, "Nomad.wav");
        break;
    case ARTIFACT:
    case SHIPWRECK_SURVIVOR:
        sample_name = DATA_COMPGEN(0x006777ec, treasureSampleName, "Treasure.wav");
        break;
    case MAGIC_SCHOOL:
    case MAGIC_SPRING:
    case MAGIC_WELL:
        sample_name = DATA_COMPGEN(0x006777e0, faerieSampleName, "Faerie.wav");
        break;
    case LIBRARY:
    case POWER_SCHOOL:
    case SCHOLAR:
    case TRAINING_GROUNDS:
    case TREE_OF_KNOWLEDGE:
    case UNIVERSITY:
    case WITCH_HUT:
        sample_name = DATA_COMPGEN(0x006777d4, gazeboSampleName, "Gazebo.wav");
        break;
    case BUOY:
    case FOUNTAIN_OF_YOUTH:
    case OASIS:
    case RALLY_FLAG:
    case WATERING_HOLE:
        sample_name = DATA_COMPGEN(0x006777c8, moraleSampleName, "Morale.wav");
        break;
    case CLOVER_FIELD:
    case FAERIE_RING:
    case FOUNTAIN_OF_FORTUNE:
    case MERMAID:
        sample_name = DATA_COMPGEN(0x006777bc, luckSampleName, "Luck.wav");
        break;
    case GARDEN_OF_REVELATION:
    case SANCTUARY:
        sample_name = DATA_COMPGEN(0x006777a8, getProtectionSampleName, "GetProtection.wav");
        break;
    case SHRINE1:
    case SHRINE2:
    case SHRINE3:
    case TEMPLE:
        sample_name = DATA_COMPGEN(0x0067779c, templeSampleName, "Temple.wav");
        break;
    case OCEAN_BOTTLE:
    case SHIPYARD:
    case SIGN:
    case STABLES:
    case TAVERN:
    case TRADING_POST:
    case WAR_MACHINE_FACTORY:
        sample_name = DATA_COMPGEN(0x00677790, storeSampleName, "Store.wav");
        break;
    case DRAGON_CITY:
        sample_name = DATA_COMPGEN(0x00677784, dragonSampleName, "Dragon.wav");
        break;
    case SEER:
        sample_name = DATA_COMPGEN(0x00677778, questSampleName, "Quest.wav");
        break;
    case SIREN:
    case WHIRLPOOL:
        sample_name = DATA_COMPGEN(0x0067776c, dangerSampleName, "Danger.wav");
        break;
    }

    if (!sample_name.empty())
        // Mac uses channel 2 here; Windows retail passes 3.
        launch_sample(sample_name.c_str(), -1, 3);
}

// Inlined into Complete's refugee-camp handler.
DC_ADDRESS(0x09a528, 0x86)
MAC_ADDRESS(0x0b8914, 0xa8)
DC_LOC(5568, 13)
short advManager::RecruitEvent(hero* who, TCreatureType creature, short available)
{
    if (who->belongs_to_human()) {
        recruitUnit dialog(&who->heroArmy, false, creature, &available,
                           eCreatureNone, NULL, eCreatureNone, NULL,
                           eCreatureNone, NULL);
        gpExec->DoDialog(&dialog);
    } else {
        AI_RecruitRefugees(who, creature, available);
    }
    return available;
}

VA(0x004aba50, 0x361)
DC_ADDRESS(0x09a5b0, 0x2e6)
MAC_ADDRESS(0x0b89bc, 0x2ec)
DC_LOC(5590, 64)
void advManager::GeneratorEvent(hero* who, NewmapCell* eventCell, type_point point)
{
    int id = gpGame->GetGeneratorId(point.x, point.y, point.z);
    generator& currentGenerator = gpGame->generatorPool[id];

    if (currentGenerator.get_owner() == giCurPlayer) {
        bool canRecruit = false;
        int i;
        std::string result;

        for (i = 0; i < 4; i++) {
            TCreatureType creature = currentGenerator.type[i];
            if (creature == eCreatureNone)
                continue;

            if (akCreatureTypeTraits[creature].level != 0) {
                canRecruit = true;
                continue;
            }

            if (currentGenerator.population[i] == 0) {
                result += format_string((*GameText)[GENERAL_TEXT_NO_CREATURES_TO_RECRUIT_FORMAT],
                    akCreatureTypeTraits[creature].m_plural_name);
                continue;
            }

            if (!who->heroArmy.Add(currentGenerator.type[i],
                                   currentGenerator.population[i], -1)) {
                result += format_string((*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                    GetArmyName(creature, currentGenerator.population[i]));
                continue;
            }

            currentGenerator.population[i] = 0;
        }

        if (result.length() > 0) {
            NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }

        if (!canRecruit)
            return;
    }

    recruitUnit* manager = new recruitUnit(&who->heroArmy, false,
        currentGenerator.type[0], &currentGenerator.population[0],
        currentGenerator.type[1], &currentGenerator.population[1],
        currentGenerator.type[2], &currentGenerator.population[2],
        currentGenerator.type[3], &currentGenerator.population[3]);
    if (!manager)
        MemError();

    manager->view_only = currentGenerator.get_owner() != giCurPlayer
                         && currentGenerator.get_owner() >= 0;
    gpExec->DoDialog(manager);
    delete manager;
}

// DC proves the original cText parameter is char*, even though this version
// never reads it. All three active source callers supply an empty literal.
// Native reward-list review: Mac 0xb906c..0xb90b0 retains two separate
// character append sites, supporting the existing if/else operators below.
// Retail expands the comma arm's append (_Xlen/_Grow/_Eos chain). A
// four-state family of resource declaration order and independent
// artifact/list counters reproduced two distinct objects without score
// movement; keep this form.
// The gold-after-artifacts test uses size() > 0 (retail keeps the sar; != 0
// folds to a mask test, 98.71 -> 98.81). DC 5737/5742 store the resource
// count into resource.m_qualifier and format that member, as retail's
// [ebp-0x20] reload does. Alone it starves the ", " append expansion
// (89.69%: one budget unit short); reading the guard slot directly in the
// leader scan, without the unevidenced `type` copy, restores it (100%).
VA(0x004abdc0, 0x6D0)
DC_ADDRESS(0x09a898, 0x532)
MAC_ADDRESS(0x0b8ca8, 0x618)  // anchor-callee ExtraInfoUnion::get_creature_bank, ret 0x14=p6
DC_LOC(5661, 132)
int advManager::CreatureBankEvent(hero* who, NewmapCell* cell, char* cText, type_point point, bool human_player)
{
    int winner;
    type_creature_bank& bank = cell->get_creature_bank();
    TCreatureType leader_monster = eCreatureNone;
    long creature_count = bank.guards.get_creature_total();
    int i;

    if (human_player) {
        int value;
        int best = 0;
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (bank.guards.armies[i] == eCreatureNone)
                continue;
            value = akCreatureTypeTraits[bank.guards.armies[i]].AI_value;
            if (value > best) {
                best = value;
                leader_monster = bank.guards.armies[i];
            }
        }
    }

    DemobilizeCurrHero(false, true);
    int seed = point.x * 0x29875 + point.y * 0x36814 + point.z * 0x3d0b5
               + 0x14075;
    SRand(seed);
    winner = DoCombat(point, who, &who->heroArmy, -1, NULL, NULL, &bank.guards,
                      seed, true, true);
    MobilizeCurrHero(0, false, true);
    if (winner)
        return 0;

    if (human_player) {
        std::vector<type_dialog_resource> resources;
        std::vector<std::string> reward_strings;
        type_dialog_resource resource;
        int i;
        std::string result;

        if (bank.reward_creatures > 0) {
            resource.resource = RES_MONSTER;
            resource.qualifier = bank.reward_creature;
            resources.push_back(resource);
            result = format_string(
                DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
                bank.reward_creatures,
                GetArmyName(bank.reward_creature, bank.reward_creatures));
            reward_strings.push_back(result);
        }

        for (i = 0; i < bank.artifacts.size(); i++) {
            resource.resource = RES_ARTIFACT;
            resource.qualifier = bank.artifacts[i];
            resources.push_back(resource);
            result = format_string(
                (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_NAME_WITH_ARTICLE_FORMAT],
                akArtifactTraits[bank.artifacts[i]].m_name);
            reward_strings.push_back(result);
        }

        for (i = 0; i <= GOLD; i++) {
            if (bank.resources[i] > 0) {
                resource.resource = i;
                resource.qualifier = bank.resources[i];
                if (i == GOLD && bank.artifacts.size() > 0)
                    resource.resource = RES_SMALL_GOLD;
                resources.push_back(resource);
                result = format_string(
                    DATA_COMPGEN(0x006778a4, resourceQuantityFormat,
                                 "%d %s"),
                    resource.qualifier, gResourceNames[i]);
                reward_strings.push_back(result);
            }
        }

        result = reward_strings[0];
        for (i = 1; i < reward_strings.size(); i++) {
            if (i == reward_strings.size() - 1)
                result += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                result += ", ";
            result += reward_strings[i];
        }

        // Retail FuncInfo 0x64c8e0 has eight states: reward_text (ebp-0x64,
        // state 6) is alive before the formatted temporary (ebp-0x74, state
        // 7, nested in 6) that is assigned into it, so the line is default
        // constructed and then assigned (85.35 -> 89.48%). The initializer
        // form yields seven states.
        std::string reward_text;
        reward_text = format_string(
            (*AdventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_REWARD_FORMAT],
            GetArmyName(leader_monster, creature_count), result.c_str());
        extended_dialog(reward_text.c_str(), resources, -1, -1, 0);
    }

    if (bank.reward_creatures > 0) {
        if (!who->heroArmy.Add(bank.reward_creature, bank.reward_creatures,
                           -1)) {
            if (human_player)
                do_monster_join_dialog(
                    who, bank.reward_creature,
                    bank.reward_creatures);
            else
                AI_join_decision(who,
                                 bank.reward_creature,
                                 bank.reward_creatures);
        }
    }

    for (i = 0; i < bank.artifacts.size(); i++) {
        type_artifact artifact(bank.artifacts[i]);
        who->GiveArtifact(artifact, 1, true);
    }

    for (i = 0; i <= GOLD; i++)
        who->GiveResource(i, bank.resources[i]);

    // Windows and Mac retail both store the bit in place; no setter call.
    cell->creature_bank_info.empty = 1;
    who->CheckLevel();
    return 1;
}

VA(0x004ac490, 0xEE)
DC_ADDRESS(0x09adcc, 0x166)
MAC_ADDRESS(0x0b9324, 0x15c)
OD_ADDRESS(0x526e60, 0x124)
DC_LOC(5805, 32)
void advManager::do_event_undead_lair(hero* current_hero, NewmapCell* cell, const char* question_text, const char* empty_text, const char* reward_text, unsigned long visited_flag, type_point point)
{
    bool human_player = current_hero->belongs_to_human();
    if (human_player) {
        NormalDialog(question_text, NORMAL_DIALOG_YESNO, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->creature_bank_info.empty) {
        if (human_player)
            NormalDialog(empty_text, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_BAD_MORALE, 0, -1, 0, -1, 0, -1, 0);
        if (!(current_hero->flags & visited_flag)) {
            current_hero->flags |= visited_flag;
            current_hero->moraleBonus--;
        }
        return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

// The ratio's numerator is loaded before the divisor is converted, the x87
// schedule the game has (one qword slot for numerator, divisor and result).
//
// Evidence: the SoD 3.1 /Od body (0x526fd0) declares every scalar C-style at
// the top in this order (the roll and the loop counters share `i`), keeps the
// weighted army value in its own long, divides with `fidiv` (no helper),
// indexes the thresholds by numGroups - 2 and places the groups through one
// running slot base; it is exact at /Od. Mac 0xb95e8 is a plain fdiv. A
// checked dividend gives the game's load order and leaves the /Od
// `fild; fidiv` alone (homm3_quotient.h); a bare cast converts both operands
// first (99.30%).
VA(0x004ac580, 0x3A7)
DC_ADDRESS(0x09af34, 0x480)
MAC_ADDRESS(0x0b9480, 0xb98)  // dc-bracket forced, ret 0x2c=p12 (unique)
DC_LOC(5851, 153)
int advManager::CombatMonsterEvent(hero* who, TCreatureType monType, int* numMons,
                                   NewmapCell* eventCell, type_point point,
                                   TCreatureType monType2, int numMons2,
                                   int numGroups2, TCreatureType monType3,
                                   int numMons3, int numGroups3)
{
    DATA(0x006776e0) static double threshold[6] = { 3.0, 2.0, 1.5, 1.0, 0.67, 0.5 };
    DATA(0x0063df94) static const int reorder_map[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
        {
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 1, 2, 3, 0, 4, 5, 6 },
            { 1, 2, 0, 3, 6, 4, 5 },
            { 1, 5, 2, 0, 3, 6, 4 },
            { 1, 4, 2, 0, 5, 3, 6 },
            { 3, 1, 4, 0, 5, 2, 6 },
            { 2, 3, 0, 4, 1, 5, 6 },
            { 1, 2, 3, 0, 4, 5, 6 }
        },
        {
            { 2, 3, 0, 4, 1, 5, 6 },
            { 2, 0, 3, 6, 4, 1, 5 },
            { 2, 0, 5, 3, 6, 1, 4 },
            { 4, 0, 2, 5, 3, 1, 6 },
            { 3, 0, 4, 2, 5, 1, 6 },
            { 2, 3, 0, 4, 1, 5, 6 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 3, 0, 4, 1, 5, 2, 6 },
            { 0, 3, 1, 6, 4, 2, 5 },
            { 0, 3, 5, 1, 6, 4, 2 },
            { 0, 4, 1, 3, 5, 2, 6 },
            { 3, 0, 4, 1, 5, 2, 6 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 0, 4, 1, 5, 2, 6, 3 },
            { 0, 4, 1, 6, 2, 5, 3 },
            { 0, 5, 1, 4, 2, 6, 3 },
            { 0, 4, 1, 5, 2, 6, 3 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 0, 1, 5, 2, 6, 3, 4 },
            { 0, 1, 5, 2, 6, 3, 4 },
            { 0, 1, 5, 2, 6, 3, 4 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        },
        {
            { 0, 1, 2, 6, 3, 4, 5 },
            { 0, 1, 2, 6, 3, 4, 5 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 },
            { 0, 0, 0, 0, 0, 0, 0 }
        }
    };

    int i;
    int result;
    int event_seed;
    int numGroups;
    int combatValue;
    long heroValue;
    double ratio;

    DemobilizeCurrHero(false, true);

    event_seed = point.x * 0x3c907 + point.y * 0x4386d + point.z * 0x4bb5f
                 + 0x25ea7;
    SRand(event_seed);

    combatValue = *numMons * akCreatureTypeTraits[monType].AI_value;
    if (monType2 != eCreatureNone)
        combatValue += numMons2 * akCreatureTypeTraits[monType2].AI_value;
    if (monType3 != eCreatureNone)
        combatValue += numMons3 * akCreatureTypeTraits[monType3].AI_value;

    // Dead in retail (never read; SoD 3.1 /Od 0x5270c9, unconfirmed in
    // Complete): the hero's army value weighted by primary skills; the game
    // still calls both getters.
    heroValue = who->heroArmy.get_AI_value()
        * (who->get_primary_skill_total() + 40) / 40;
    ratio = HOMM3_CHECKED_OPERAND(
                static_cast<double>(who->heroArmy.get_AI_value()))
            / combatValue;

    for (numGroups = 7; numGroups > 2; numGroups--) {
        if (ratio < threshold[numGroups - 2])
            break;
    }

    i = Random(1, 100);
    if (i <= 20)
        numGroups--;
    if (i >= 80 && numGroups < armyGroup::ARMY_GROUP_SLOT_COUNT)
        numGroups++;

    if (monType2 != eCreatureNone)
        numGroups -= numGroups2;
    if (monType3 != eCreatureNone)
        numGroups -= numGroups3;
    if (numGroups < 1)
        numGroups = 1;
    if (numGroups > *numMons)
        numGroups = *numMons;

    armyGroup army_group;
    int firstSlot = 0;
    for (i = 0; i < numGroups; i++) {
        army_group.armies[firstSlot + i] = monType;
        army_group.numTroops[firstSlot + i] = *numMons / numGroups
                                              + (*numMons % numGroups > i);
    }

    // Mac 0xb9990 and DC events.cpp:5923 call SRandom. Windows folds
    // Random/SRandom at 0x50b230, so its relocation label cannot choose
    // between them. Both creature helpers retain their version-aware
    // game wrappers, which contain the DC-named global helper calls.
    if (gpGame->isBaseCreature(monType)
        && numGroups > 1
        && monType2 == eCreatureNone
        && monType3 == eCreatureNone
        && SRandom(1, 100) <= 50)
        army_group.armies[firstSlot + numGroups / 2]
            = gpGame->upgradedCreatureType(monType);
    firstSlot += numGroups;

    if (monType2 != eCreatureNone) {
        for (i = 0; i < numGroups2; i++) {
            army_group.armies[firstSlot + i] = monType2;
            army_group.numTroops[firstSlot + i] =
                numMons2 / numGroups2 + (numMons2 % numGroups2 > i);
        }
        firstSlot += numGroups2;
    }

    if (monType3 != eCreatureNone) {
        for (i = 0; i < numGroups3; i++) {
            army_group.armies[firstSlot + i] = monType3;
            army_group.numTroops[firstSlot + i] =
                numMons3 / numGroups3 + (numMons3 % numGroups3 > i);
        }
    }

    if (monType2 != eCreatureNone || monType3 != eCreatureNone) {
        // DC names both arrays; Mac copies their slots without memcpy calls.
        TCreatureType tempArmies[armyGroup::ARMY_GROUP_SLOT_COUNT];
        int tempNumTroops[armyGroup::ARMY_GROUP_SLOT_COUNT];
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            tempArmies[i] = army_group.armies[i];
            tempNumTroops[i] = army_group.numTroops[i];
        }
        for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            army_group.armies[i] =
                tempArmies[reorder_map[numGroups][numGroups3][i]];
            army_group.numTroops[i] =
                tempNumTroops[reorder_map[numGroups][numGroups3][i]];
        }
    }

    result = DoCombat(point, who, &who->heroArmy, -1, NULL, NULL,
                      &army_group, event_seed, true, false);
    *numMons = army_group.get_creature_total(monType);
    MobilizeCurrHero(0, false, true);
    return result;
}

// The owner byte is read into a local before Deallocate runs and only spent
// afterwards, because the hero record does not survive the call.
// The whole fizzle is FizzleCenter inlined at its only call site.
VA(0x004ac930, 0x163)
DC_ADDRESS(0x09b3b4, 0x94)
MAC_ADDRESS(0x0ba018, 0xd8)
OD_ADDRESS(0x527520, 0xb2)
DC_LOC(6007, 20)
void advManager::HeroLoses(hero* who, int vanish_sound)
{
    if (!who)
        return;

    CompleteDraw(false);
    UpdateScreen(0, 0);

    int owner = who->playerOwner;
    who->Deallocate(true, false);
    FizzleCenter(vanish_sound);

    UpdateRadar(true, true, false, false, false);
    advWindow->UpdateHeroLocators(-1, true, true);
    if (gpGame->sMapHeader.m_lossCondition.heroKilled(who)) {
        gpGame->sMapHeader.m_lossCondition.playerLoser = owner;
        CheckEndGame(0);
    }
}

VA(0x004acaa0, 0x106)
DC_ADDRESS(0x09b448, 0x11a)
MAC_ADDRESS(0x0ba0f0, 0x16c)
OD_ADDRESS(0x527600, 0x172)
DC_LOC(6030, 43)
void advManager::DoWhirlpool(hero* who)
{
    if (!gpGame->IsHuman(who->playerOwner))
        return;
    if (who->IsWieldingArtifact(eArtifactSeaCaptainsHat))
        return;

    int i;
    int weakestValue = 99999999;
    int weakestArmy = -1;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (who->heroArmy.numTroops[i] > 0) {
            int value = who->heroArmy.numTroops[i]
                * akCreatureTypeTraits[who->heroArmy.armies[i]].baseFightValue;
            if (value < weakestValue) {
                weakestValue = value;
                weakestArmy = i;
            }
        }
    }

    if (who->heroArmy.GetNumArmies() > 1) {
        who->heroArmy.numTroops[weakestArmy] >>= 1;
        if (!who->heroArmy.numTroops[weakestArmy])
            who->heroArmy.armies[weakestArmy] = eCreatureNone;
    } else if (who->heroArmy.numTroops[weakestArmy] > 1) {
        who->heroArmy.numTroops[weakestArmy] >>= 1;
    }

    NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WHIRLPOOL],
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

VA(0x004acbb0, 0xE4)
DC_ADDRESS(0x09b564, 0x10c)
MAC_ADDRESS(0x0ba25c, 0x10c)
OD_ADDRESS(0x5277d0, 0xe1)
DC_LOC(6076, 37)
void advManager::FizzleCenter(int whichSound)
{
    if (!bShowIt)
        return;
    switch (whichSound) {
    case FIZZLE_SOUND_KILL_FADE:
        strcpy(gText, DATA_COMPGEN(0x00677740, killFadeSampleName, "killfade.82M"));
        break;
    case FIZZLE_SOUND_PICKUP:
        sprintf(gText,
                DATA_COMPGEN(0x00670268, pickupSampleFormat, "pickup%02d.82M"),
                Random(1, 7));
        break;
    default:
        return;
    }
    // Mac uses channel 2 here; Windows retail passes 3.
    launch_sample(gText, -1, 3);
    gpMouseManager->HidePointer();
    gpWindowManager->SaveFizzleSourceX(0xc0, 0xa0, 0xe0, 0xe0);
    CompleteDraw(false);
    gpWindowManager->FizzleForwardX(0xc0, 0xa0, 0xe0, 0xe0, 0x41);
    gpMouseManager->ShowPointer(false);
}

VA(0x004acca0, 0xC3)
DC_ADDRESS(0x09b670, 0x118)
MAC_ADDRESS(0x0ba368, 0x134)
OD_ADDRESS(0x5278f0, 0x109)
DC_LOC(6118, 27)
void advManager::DoAIEvent(NewmapCell* cell, hero* current_hero, type_point point)
{
    if (point.x == current_hero->targetX
        && point.y == current_hero->targetY
        && point.z == current_hero->targetZ)
        current_hero->targetX = current_hero->targetY = -1;

    current_hero->currMobility--;
    current_hero->currMobility = max(current_hero->currMobility, 0);
    DispatchEvent(current_hero, cell, point, false);

    if (current_hero->playerOwner != -1)
        current_hero->CheckLevel();
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(0);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);
}

VA(0x004acd70, 0x365)
DC_ADDRESS(0x09b788, 0x1e8)
MAC_ADDRESS(0x0ba49c, 0x330)
OD_ADDRESS(0x527a40, 0x309)
DC_LOC(6149, 91)
int advManager::DoNetCombat(CNetMsg* netMsg)
{
    type_point point;
    hero* leftHero = NULL;
    armyGroup* leftArmyGroup = NULL;
    town* rightTown = NULL;
    hero* rightHero = NULL;
    armyGroup* rightArmyGroup = NULL;
    int right_player = -1;
    int iSeed;
    int iFromWho;
    signed char iWinner;

    CCombatInitMsg combatInitMsg;
    combatInitMsg.readMessage(netMsg);

    if (IsIconic(hwndApp))
        ShowWindow(hwndApp, SW_RESTORE);
    SetForegroundWindow(hwndApp);

    ReceiveHeroTownData(&combatInitMsg, &iFromWho, point,
                        &leftHero, &leftArmyGroup, &right_player,
                        &rightTown, &rightHero, &rightArmyGroup,
                        &iSeed, &iWinner,
                        &gbRetreatWin, &gbSurrenderWin);

    int leftPlayer = leftHero->playerOwner;
    if (gbRemoteOn && !gbThisNetGotAdventureControl) {
        if (rightHero)
            SetHeroContext(rightHero->id, 0, true, true);
        else if (rightTown)
            SetTownContext(rightTown->id, true, true);
    }

    iWinner = DoCombat(point, leftHero, leftArmyGroup, right_player,
                      rightTown, rightHero, rightArmyGroup, iSeed, false, false);

    if (!gpGame->IsHuman(leftPlayer))
        SendHeroTownData(point, leftHero, leftArmyGroup, right_player,
                         rightTown, rightHero, rightArmyGroup, iSeed,
                         iFromWho, iWinner,
                         gbRetreatWin, gbSurrenderWin);

    if (leftArmyGroup)
        delete leftArmyGroup;
    if (rightArmyGroup)
        delete rightArmyGroup;
    if (rightTown)
        delete rightTown;
    if (rightHero)
        delete rightHero;
    if (leftHero)
        delete leftHero;

    gbRetreatWin = false;
    gbSurrenderWin = false;
    return 1;
}

// The combat-init payload's two serializers, slots 0 and 1 of vtable
// 0x63e508. Their scalar prefix is written by SendHeroTownData and read
// back by ReceiveHeroTownData; the tail hands the five sub-objects to the
// serializers they own - armyGroup's, town's and hero's - with the
// CURRENT save version baked in, because a net packet is never a
// back-level file.
const int g_netCombatSaveVersion = 42;

VA(0x004ad1f0, 0x148)
MAC_ADDRESS(0x0ba8b4, 0x290)  // anchor-vtable 0x63e508 slot 0; anchor-callee town::load + hero::load, retail-only
OD_ADDRESS(0x528090, 0x181)
bool CCombatInitMsg::read(TAbstractFile* infile)
{
    infile->read(&m_point, sizeof(m_point));
    m_hasLeftHero = readValue<char>(infile) != 0;
    m_hasRightTown = readValue<char>(infile) != 0;
    m_hasRightHero = readValue<char>(infile) != 0;
    m_seed = readValue<int>(infile);
    m_winner = readValue<char>(infile);
    m_retreatWin = readValue<char>(infile) != 0;
    m_combatSurrender = readValue<char>(infile) != 0;
    m_leftOwner = readValue<char>(infile);
    m_leftGold = readValue<int>(infile);
    m_rightOwner = readValue<char>(infile);
    m_rightGold = readValue<int>(infile);

    m_leftArmyGroup.load(infile);
    m_rightArmyGroup.load(infile);
    m_town.load(infile, g_netCombatSaveVersion);
    m_leftHeroData.load(infile, g_netCombatSaveVersion);
    m_rightHeroData.load(infile, g_netCombatSaveVersion);
    return true;
}

// The mirror.
//
// Evidence: the SoD 3.1 /Od body (0x528280) calls each sub-object's save()
// on the message itself; the incremental jump table's buckets give it and
// both singleselectionwindow overrides the non-const name (2579, 3896, 6733;
// the const names miss), so the family's virtual write is not const.
VA(0x004ad340, 0x126)
MAC_ADDRESS(0x0bab44, 0x228)  // anchor-vtable 0x63e508 slot 1; anchor-callee town::save + hero::save, retail-only
bool CCombatInitMsg::write(TAbstractFile* outfile)
{
    outfile->write(&m_point, sizeof(m_point));
    writeValue<char>(outfile, m_hasLeftHero);
    writeValue<char>(outfile, m_hasRightTown);
    writeValue<char>(outfile, m_hasRightHero);
    writeValue<int>(outfile, m_seed);
    writeValue<char>(outfile, m_winner);
    writeValue<char>(outfile, m_retreatWin);
    writeValue<char>(outfile, m_combatSurrender);
    writeValue<char>(outfile, m_leftOwner);
    writeValue<int>(outfile, m_leftGold);
    writeValue<char>(outfile, m_rightOwner);
    writeValue<int>(outfile, m_rightGold);

    m_leftArmyGroup.save(outfile);
    m_rightArmyGroup.save(outfile);
    m_town.save(outfile);
    m_leftHeroData.save(outfile);
    m_rightHeroData.save(outfile);
    return true;
}

// E:\gamedcs\events.cpp:6248/6261 - the RAII pause DoCombat holds across a
// whole battle; the class shape lives in events.h. Inlined at DoCombat's
// entry and at each of its two returns: Pause() plus the solo-seat marking
// on the way in; Resume() plus the seat clearing - gated on this machine
// still being the solo seat - on the way out.
DC_ADDRESS(0x09ce40, 0x70)
DC_LOC(6248, 11)
inline CTurnDurationPause::CTurnDurationPause()
{
    g_turnDuration.Pause();
    if (gbGoSolo) {
        gpGame->player[giSoloPos].isLocal = true;
        gpGame->player[giSoloPos].isHuman = true;
    }
}

// This is a written destructor.
VA(0x004ae9b0, 0x50)
DC_ADDRESS(0x09ceb0, 0x74)
MAC_ADDRESS(0x0bc600, 0xc0)
OD_ADDRESS(0x5295a0, 0x69)
DC_LOC(6261, 9)
inline CTurnDurationPause::~CTurnDurationPause()
{
    g_turnDuration.Resume();
    if (gbGoSolo && giCurPlayer == giSoloPos) {
        gpGame->player[giSoloPos].isLocal = false;
        gpGame->player[giSoloPos].isHuman = false;
    }
}

// cText/alternate_layout ride to SetupCombat; bFinishHeroes gates the
// level-pick wait.  All callees are already declared (cmbtmgr.h,
// remotedlg.h, exec.h, game.h).
// Spell-array consolidation: removing army's duplicate spellInfluence
// overlay makes its copy constructor exact, but moves this body's current
// score 98.5379 -> 98.1758 without changing its source. Disposable Gruntz
// forest search (seed 20260906, baseline + 16 variants per placement):
// before this function all variants retain 98.1758; before TU includes,
// two islands appear and 10 variants recover 98.5379. No probe declarations
// are retained. The later retail-proven TPalette16 consolidation recovers
// 98.5379 in production without noise; preserve both canonical types.
// Goto audit: DC line 6482 destroys CWaitForRemoteBattleDlg before branching
// to the common aftermath (dc 0x9bd66 -> 0x9c012). A bool/byte remote-battle
// result guarding local setup scores 92.5247%; a breakable for scope scores
// 92.5181%, and do/while with break scores 71.2640%, versus 98.5379%.
// The direct forward exit to combatFinished preserves the dialog's destruction
// before the common aftermath. With canonical finish helpers it is byte-flat
// against the former do/while(0)+continue model (95.6234), without an artificial
// one-iteration loop or an outer scope around the aftermath.
// DC 6654..6670 restores HeroLoses calls and left/right/neither case order,
// replacing three pasted helper expansions and all four inline-depth pins.
// This recovers retail's three retained FizzleCenter calls followed by three
// retained HeroLoses calls. GetArmyName(1/2), Game::get_cell and text operator[]
// raise that unpinned model from 93.9236 to 95.6386; DC's sText[256] and SRandom
// give 95.6234. The old pinned implementation was 97.9862, not an unpinned peak.
// Remaining calls: town cleanup uses _Tidy instead of delete; CNetMsg's ctor
// remains out of line; the final CTurnDurationPause destructor also remains
// a call. CCombatInitMsg's destructor now correctly stays out of line.
// DC uses DestroyMsg for its pointer payload; Complete's independently proven
// CWaitForRemoteBattleDlg owns the payload by value, so no DestroyMsg is added.
// Mac 0xbb1a0 passes the embedded payload at dialog+0x78. After setting the
// winner, 0xbbcb8..0xbbd08 destroys the pause handler, payload members and
// dialog base on both received/not-received exits, matching its implicit dtor.
// Logical bool/byte replay spellings are byte-flat. A direct stats argument
// does not compile: the DC member records independently prove stats private.
// Pause-guard source tests (header declaration versus CPP-owned in-class or
// ordinary out-of-class bodies) are flat at 95.6234 and keep its dtor exact.
// DC netmsg.h:488..494 confirms CHeroLevelUpdateMsg's two memcpy calls, not
// counted loops; Mac's numSSs store ahead of its first BlockMoveData puts
// both scalar stores before the copies (netmsg.h), as retail schedules them.
// Quick combat keeps DC 6326..6356's if/else winner and its winner == 0 /
// winner == 1 selection (loser first, as DC and Mac 0xbafc0 store it); VC6
// threads the known winner, which puts retail's winner = 1 arm after the
// epilogue. Windows retail has no draw arm there (Mac 0xbaf6c's draw check
// is not folded: 90.81%).
// Retail calls SRandom for the default seed. The replay flag is cleared and
// then set under both solo conditions (retail `xor al,al` ahead of the
// tests), not selected by a ternary: 95.53 -> 96.99%. DC 6255/6256 write the
// pause's solo-seat marking as two statements in events.cpp, isLocal first,
// and retail re-indexes the player row for the second byte store; that
// costs the constructor 69 inline units, which leaves the final pause
// destructor 68 of its 72 (96.22%, against 96.99% for a shared-row helper).
// Single-statement bodies are unbraced, as DC's consecutive line records
// show (6308/6309, 6326..6329, 6538..6541, 6683/6684, against 6696/6697's
// own brace line). With the threaded quick-combat selection that keeps the
// final CTurnDurationPause destructor and the HeroLoses expansions as retail
// (97.82 -> 97.85%); DC's gbInCombat-before-saves order and loser-first
// combatFinished arms give 97.88%. Braced bodies push the fourth HeroLoses
// site over its budget (93.38%).
// MAKELONG packs the necromancy dialog's count/type qualifier (97.88 ->
// 97.90%).
// Retail expands the town delete's string _Tidy and keeps both hero
// deletes' calls; see the draw-arm note below for the budget that does it.
// The default seed is Random, not SRandom: DC line 6309 and Mac's bl to
// random (0x130cf4) agree; the pickup sample keeps SRandom (DC 6628).
// DC 6336..6362 and Mac 0xbaf6c also keep a draw arm in the quick-combat
// path (both CheckForHeroDefeatWin calls, then the winner/loser arm), with
// its own loser/winning_player pair (DC sp+0x5c/0x58, against the
// aftermath's sp+0x54/0x50). DC 6535 compares both heroes' tactics bytes
// directly; this DC body keeps every header inline out of line and has no
// hero.h residue, so no getSecondarySkill call. VC6 folds the draw arm, but
// its front-end size gives the town delete's nested _Tidy the budget retail
// spends on it while the fourth HeroLoses site still stays a call
// (98.27 -> 99.62%). Alone, the draw arm expands that fourth site (94.66%).
// /Od SoD 3.1 (0x528470, 3312 bytes): the six text lookups call
// TTextResource::operator[], and the locals stand in another order: bool
// rightHuman, leftHuman are declared before turnDurationPause and assigned
// after it; the quick-combat block is `int result; NewmapCell* target;
// hero* loser; int winning_player;`, result set by the if/else, then
// `int iWinner = result;` and `return result;`; bSaveShowIt, iSavePlayer,
// winnerId and iFromWho are declared in that order ahead of the remote
// dialog; target ahead of sText; loser and winning_player only at
// combatFinished, ahead of iWinner. A body written so is byte-equal to the
// /Od one but scores 99.49 here (frame slots and one hoisted reload of
// iRightPlayer); this order with GetText is the one exact spelling known,
// and any single change to it (one operator[], one moved declaration)
// gives 99.62 with the reload of iRightPlayer at combatFinished sunk into
// both arms. Kept exact; the lookups stay GetText until the callees
// expanded here are as the /Od build has them.
VA(0x004ad470, 0x1531)
DC_ADDRESS(0x09b970, 0x9ec)
MAC_ADDRESS(0x0bad6c, 0x1770)  // anchor-callee CTurnDuration::Pause, ret 0x28=p11 (unique)
OD_ADDRESS(0x528470, 0xcf0)
DC_LOC(6283, 427)
int advManager::DoCombat(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long iRightPlayer, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int iSeed, bool bFinishHeroes, bool alternate_layout)
{
    int iLeftPlayer = leftHero ? leftHero->playerOwner : -1;
    bool rightHuman;
    bool leftHuman;
    CTurnDurationPause turnDurationPause;

    rightHuman = iRightPlayer >= 0 && gpGame->IsHuman(iRightPlayer);
    leftHuman = iLeftPlayer >= 0 && gpGame->IsHuman(iLeftPlayer);
    if (iSeed == -1)
        iSeed = Random(1, 1000);
    DemobilizeCurrHero(false, true);
    Reseed(0, 0);

    bool replay = false;
    if (gbGoSolo && gbGoSoloTest)
        replay = true;
    if (!rightHuman && !leftHuman && !replay) {
        int result;
        NewmapCell* target;
        hero* loser;
        int winning_player;
        target = gpGame->get_cell(point);
        if (AI_quick_combat(leftHero, rightHero, *rightArmyGroup, rightTown,
                            target))
            result = 0;
        else
            result = 1;
        int iWinner = result;
        if (iWinner == -1) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                    iLeftPlayer, rightHero)
                || gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                       iRightPlayer, leftHero))
                CheckEndGame(0);
        } else {
            if (iWinner == 0) {
                loser = rightHero;
                winning_player = iLeftPlayer;
            } else if (iWinner == 1) {
                loser = leftHero;
                winning_player = iRightPlayer;
            }
            if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                    winning_player, loser))
                CheckEndGame(0);
        }
        MobilizeCurrHero(0, false, true);
        return result;
    }

    gpMouseManager->SetPointer(2, mouseManager::DEFAULT_SET);
    gpMouseManager->ShowPointer(true);
    gbInCombat = 1;
    int bSaveShowIt;
    int iSavePlayer;
    iSavePlayer = giCurPlayer;
    bSaveShowIt = bShowIt;

    if (iLeftPlayer >= 0 && iRightPlayer >= 0
        && gpGame->IsHuman(iRightPlayer)) {
        if (!gpGame->IsLocalHuman(iRightPlayer)) {
            iCombatControlNetPos[0] = gpGame->GetLocalPlayerGamePos();
            iCombatControlNetPos[1] = iRightPlayer;
            SendHeroTownData(point, leftHero, leftArmyGroup, iRightPlayer,
                             rightTown, rightHero, rightArmyGroup, iSeed,
                             iRightPlayer, 0, false, false);
            if (!gpGame->IsHuman(iLeftPlayer)) {
                signed char winnerId;
                int iFromWho;
                CWaitForRemoteBattleDlg dlg;
                dlg.Wait(iRightPlayer);
                if (dlg.m_combatInitMsgReceived) {
                    hero* tleftHero;
                    armyGroup* tleftArmyGroup;
                    int temp_right_player;
                    town* trightTown;
                    hero* trightHero;
                    armyGroup* trightArmyGroup;
                    ReceiveHeroTownData(&dlg.m_combatInitMsg, &iFromWho,
                                        point, &tleftHero, &tleftArmyGroup,
                                        &temp_right_player, &trightTown,
                                        &trightHero, &trightArmyGroup, &iSeed,
                                        &winnerId, &gbRetreatWin,
                                        &gbSurrenderWin);
                    if (trightTown) {
                        *rightTown = *trightTown;
                        delete trightTown;
                    }
                    if (trightHero) {
                        *rightHero = *trightHero;
                        delete trightHero;
                    }
                    if (tleftHero) {
                        *leftHero = *tleftHero;
                        delete tleftHero;
                    }
                    if (tleftArmyGroup) {
                        *leftArmyGroup = *tleftArmyGroup;
                        delete tleftArmyGroup;
                    }
                    if (trightArmyGroup) {
                        *rightArmyGroup = *trightArmyGroup;
                        delete trightArmyGroup;
                    }
                    gpCombatManager->winner = winnerId;
                } else {
                    gpCombatManager->winner = 0;
                }
                goto combatFinished;
            }
        } else if (!gpGame->IsLocalHuman(iLeftPlayer)) {
            bShowIt = 1;
            gpGame->TurnOffAIMusic();
            const char* target;
            char sText[256];  // DC sText[256]
            if (rightTown)
                target = (*GameText)[GENERAL_TEXT_ATTACK_TARGET_TOWN];
            else if (rightHero)
                target = (*GameText)[GENERAL_TEXT_ATTACK_TARGET_HERO];
            else
                target = (*GameText)[GENERAL_TEXT_ATTACK_TARGET_GARRISON];
            sprintf(sText, (*GameText)[GENERAL_TEXT_TOWN_UNDER_ATTACK_FORMAT],
                    gpGame->GetPlayerName(iRightPlayer), target);
            gpGame->WaitForPlayer(sText, iRightPlayer);
        }
    }

    bShowIt = 1;
    gpCombatManager->SetupCombat(point, leftHero, leftArmyGroup, iRightPlayer,
                                 rightTown, rightHero, rightArmyGroup,
                                 point.x, point.y, iSeed, alternate_layout);
    if (!leftHuman)
        AI_arrange_army_for_combat(leftHero, rightHero, *rightArmyGroup);
    // hero::get_secondary_skill for the two Tactics reads measures 94.92.
    if (!rightHuman && rightHero
        && rightHero->SSLevel[eSecSkillBattleTactics]
               > leftHero->SSLevel[eSecSkillBattleTactics])
        AI_arrange_army_for_combat(rightHero, leftHero, *leftArmyGroup);
    if (giHighMemBuffer > 2900)
        gAdvDisposeLevel = 2;
    else if (giHighMemBuffer > 900)
        gAdvDisposeLevel = 1;
    gpExec->CallManager(gpCombatManager);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);
    gAdvDisposeLevel = 0;
    if (leftHero)
        leftHero->CheckLevel();
    if (rightHero) {
        if (gbRemoteOn && rightHuman && leftHuman
            && gpCombatManager->winner == COMBAT_WINNER_RIGHT) {
            if (gpGame->IsLocalHuman(rightHero->playerOwner)) {
                rightHero->CheckLevel();
                CHeroLevelUpdateMsg msg(rightHero->id, rightHero->numSSs,
                                        rightHero->SSLevel, rightHero->stats);
                TransmitRemoteData(&msg, giCurPlayer, false, true);
            } else {
                CLevelPickWaitDlg dlg;
                dlg.WaitForLevels(rightHero->playerOwner);
                if (dlg.m_playerDropped)
                    rightHero->CheckLevel();
            }
        } else {
            rightHero->CheckLevel();
        }
    }


combatFinished:
    hero* loser;
    int winning_player;  // DC winning_player
    int iWinner = gpCombatManager->winner;
    if (iWinner != 0)
        gpGame->worldMap.notifyHeroDefeated(leftHero->id, iRightPlayer);
    if (iWinner != 1) {
        if (rightHero)
            gpGame->worldMap.notifyHeroDefeated(rightHero->id, iLeftPlayer);
        else
            gpGame->worldMap.notifyMonsterDefeated(point, iLeftPlayer);
    }
    if (iWinner == -1) {
        if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                iLeftPlayer, rightHero)
            || gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                   iRightPlayer, leftHero))
            CheckEndGame(0);
    } else {
        if (iWinner == 0) {
            loser = rightHero;
            winning_player = iLeftPlayer;
        } else if (iWinner == 1) {
            loser = leftHero;
            winning_player = iRightPlayer;
        }
        gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
            winning_player, loser);
    }

    if (gpCombatManager->SkeletonsCreated > 0 && iWinner == 0
        && gpGame->IsLocalHuman(iLeftPlayer)) {
        sprintf(gText, "pickup%02d.82M", SRandom(1, 7));
        SAMPLE2 sample = LoadPlaySample(gText);
        if (gpCombatManager->SkeletonsCreated == 1) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_NECROMANCY_RAISE_ONE_FORMAT],
                    GetArmyName(gpCombatManager->skeleton_type, 1));
        } else {
            sprintf(gText, (*GameText)[GENERAL_TEXT_NECROMANCY_RAISE_MANY_FORMAT],
                    gpCombatManager->SkeletonsCreated,
                    GetArmyName(gpCombatManager->skeleton_type, 2));
        }
        NormalDialog(
            gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER,
            MAKELONG(gpCombatManager->skeleton_type,
                     gpCombatManager->SkeletonsCreated),
            -1, 0, -1, 15000, -1, 0);
        gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures();
        ClearMemSample(sample);
    }

    if (bFinishHeroes) {
        switch (gpCombatManager->winner) {
        case COMBAT_WINNER_LEFT:
            if (rightTown && rightHero
                && rightTown->garrisonHero == rightHero->id)
                HeroLoses(rightHero, -1);
            else
                HeroLoses(rightHero, 0);
            break;
        case COMBAT_WINNER_RIGHT:
            HeroLoses(leftHero, 0);
            break;
        case COMBAT_WINNER_NONE:
            HeroLoses(leftHero, 0);
            if (rightTown && rightHero
                && rightTown->garrisonHero == rightHero->id)
                HeroLoses(rightHero, -1);
            else
                HeroLoses(rightHero, 0);
            break;
        }
    }

    bShowIt = bSaveShowIt;
    giCurPlayer = iSavePlayer;
    if (!gpCurPlayer->IsHuman()) {
        if (!gbRemoteOn)
            gpGame->ShowComputerScreen();
        gpGame->TurnOnAIMusic();
        SetNoDialogMenus(0);
    } else {
        SetNoDialogMenus(1);
    }
    MobilizeCurrHero(0, false, true);
    if (bFinishHeroes) {
        gbRetreatWin = false;
        gbSurrenderWin = false;
    }
    gbInCombat = 0;
    gpMouseManager->ShowPointer(true);
    CheckEndGame(0);
    return gpCombatManager->winner;
}

VA(0x004aeb50, 0x390)
DC_ADDRESS(0x09c35c, 0x1f8)
MAC_ADDRESS(0x0bc6c0, 0xc54)
DC_LOC(6725, 38)
void advManager::SendHeroTownData(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long right_player, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int iSeed, int toWhoNetPos, int iWinner, bool bRetreatWin, bool bCombatSurrender)
{
    int result;
    CCombatInitMsg msg;
    // Dead in retail (never read; SoD 3.1 /Od 0x529a76, unconfirmed in
    // Complete): a counter cleared after the message is built and never used.
    int status = 0;

    msg.m_point = point;
    msg.m_hasLeftHero = leftHero != NULL;
    msg.m_hasRightHero = rightHero != NULL;
    msg.m_hasRightTown = rightTown != NULL;
    msg.m_seed = iSeed;
    msg.m_winner = iWinner;
    msg.m_retreatWin = bRetreatWin;
    msg.m_combatSurrender = bCombatSurrender;
    msg.m_leftOwner = leftHero ? leftHero->playerOwner : -1;
    msg.m_leftGold = leftHero
        ? gpGame->player[leftHero->playerOwner].resources[GOLD] : 0;
    msg.m_rightOwner = right_player;
    msg.m_rightGold = rightHero
        ? gpGame->player[rightHero->playerOwner].resources[GOLD] : 0;

    msg.m_leftArmyGroup = *leftArmyGroup;
    msg.m_rightArmyGroup = *rightArmyGroup;
    if (rightTown)
        msg.m_town = *rightTown;
    if (leftHero)
        msg.m_leftHeroData = *leftHero;
    if (rightHero)
        msg.m_rightHeroData = *rightHero;

    result = msg.send(toWhoNetPos, false, true);
    if (!result)
        ShutDown(NULL);
}

VA(0x004aeee0, 0x3DF)
DC_ADDRESS(0x09c554, 0x224)
MAC_ADDRESS(0x0bd314, 0xbe4)
DC_LOC(6781, 61)
void advManager::ReceiveHeroTownData(CCombatInitMsg* pCombatInitMsg, int* iFromWho, type_point& point, hero** leftHero, armyGroup** leftArmyGroup, int* right_player, town** rightTown, hero** rightHero, armyGroup** rightArmyGroup, int* iSeed, signed char* iWinner, bool* bRetreatWin, bool* bCombatSurrender)
{
    int bLeftHero;
    int hasRightHero;
    int hasRightTown;

    *leftHero = NULL;
    *leftArmyGroup = NULL;
    *rightTown = NULL;
    *rightHero = NULL;
    *rightArmyGroup = NULL;
    *right_player = -1;
    bLeftHero = hasRightHero = hasRightTown = 0;

    *iFromWho = pCombatInitMsg->get_header().m_from;
    point = pCombatInitMsg->m_point;
    bLeftHero = pCombatInitMsg->m_hasLeftHero;
    hasRightTown = pCombatInitMsg->m_hasRightTown;
    hasRightHero = pCombatInitMsg->m_hasRightHero;
    *iSeed = pCombatInitMsg->m_seed;
    *iWinner = pCombatInitMsg->m_winner;
    *bRetreatWin = pCombatInitMsg->m_retreatWin;
    *bCombatSurrender = pCombatInitMsg->m_combatSurrender;

    int leftOwner = pCombatInitMsg->m_leftOwner;
    if (leftOwner > 0)
        gpGame->player[leftOwner].resources[GOLD] = pCombatInitMsg->m_leftGold;
    *right_player = pCombatInitMsg->m_rightOwner;
    int rightOwner = *right_player;
    if (rightOwner > 0)
        gpGame->player[rightOwner].resources[GOLD] = pCombatInitMsg->m_rightGold;

    *leftArmyGroup = new armyGroup;
    **leftArmyGroup = pCombatInitMsg->m_leftArmyGroup;
    *rightArmyGroup = new armyGroup;
    **rightArmyGroup = pCombatInitMsg->m_rightArmyGroup;

    if (hasRightTown) {
        *rightTown = new town;
        **rightTown = pCombatInitMsg->m_town;
    }

    iCombatControlNetPos[0] = *iFromWho;
    iCombatControlNetPos[1] = gpGame->GetLocalPlayerGamePos();

    if (bLeftHero) {
        *leftHero = new hero;
        **leftHero = pCombatInitMsg->m_leftHeroData;
    }
    if (hasRightHero) {
        *rightHero = new hero;
        **rightHero = pCombatInitMsg->m_rightHeroData;
    }
}

// CWaitForRemoteBattleDlg has no user-declared destructor (the inherited
// CAnimatedDlg virtual destructor keeps it virtual).

// COMDAT pairing: std::_Sort<SpellID, spell_level_order>. The label key
// omits the predicate: retail_labels' algorithm key reads only a `struct`
// (U) functor as the predicate, and spell_level_order is a class.
VA_COMPGEN(0x004b00b0, 0x294, STD_SORT, SpellID)

// COMDAT pairing: std::_Sort_0<SpellID, spell_level_order>.
VA_COMPGEN(0x004afcb0, 0x350, STD_SORT_0, SpellID)

// COMDAT pairing: std::_Unguarded_partition<SpellID, spell_level_order>.
VA_COMPGEN(0x004b0400, 0x123, STD_UNGUARDED_PARTITION, SpellID)

// COMDAT pairing: std::_Unguarded_insert<SpellID, spell_level_order>.
VA_COMPGEN(0x004b0350, 0xAB, STD_UNGUARDED_INSERT, SpellID)

// COMDAT pairing: ccombatinitmsg::1CCombatInitMsg.
VA_COMPGEN(0x004ad130, 0xB4, IMPLICIT_DTOR, ccombatinitmsg)
MAC_COMPGEN_ADDRESS(0x0ba7cc, 0x90, IMPLICIT_DTOR, ccombatinitmsg)

// COMDAT pairing: clevelpickwaitdlg::1CLevelPickWaitDlg.
VA_COMPGEN(0x004aeb00, 0x4B, IMPLICIT_DTOR, clevelpickwaitdlg)
MAC_COMPGEN_ADDRESS(0x0bc4dc, 0x6c, IMPLICIT_DTOR, clevelpickwaitdlg)

// COMDAT pairing: vector<std::string>::insert(pos, n, val); its
// single-element sibling and cleanup/copy/fill chain are claimed in seerhut.
VA_COMPGEN(0x004af550, 0x2A5, VECTOR_INSERT, string)

// COMDAT pairing: std::_Construct<std::string>.
VA_COMPGEN(0x004afb40, 0x167, STD_CONSTRUCT, string)

// COMDAT pairing: vector<std::string>::~vector.
VA_COMPGEN(0x004af2c0, 0x6B, VECTOR_DTOR, string)

VA_COMPGEN(0x004af330, 0x13, VECTOR_SIZE, type_dialog_resource)

VA_COMPGEN(0x0054cba0, 0x1C5, VECTOR_INSERT, type_dialog_resource)

// COMDAT pairing: town's implicit destructor.
VA_COMPGEN(0x004ad0e0, 0x4A, IMPLICIT_DTOR, town)
MAC_COMPGEN_ADDRESS(0x0ba85c, 0x58, IMPLICIT_DTOR, town)

VA_COMPGEN(0x004aea00, 0xFD, IMPLICIT_DTOR, CWaitForRemoteBattleDlg)
MAC_COMPGEN_ADDRESS(0x0bc548, 0xb8, IMPLICIT_DTOR, CWaitForRemoteBattleDlg)
