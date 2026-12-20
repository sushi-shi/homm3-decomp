#include "terrain.h"
#include "va.h"
#include "includes.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#include "mapcell.h"
#include "findpath.h"
#include "game.h"
#include "netmsg.h"
#include "events.h"
#include "text.h"

#include "advmgr.h"
#include "adventuremapwindow.h"
#include "advmgr_objects.h"
#include "ai_combat.h"
#include "ai_player.h"
#include "cmbtmgr.h"
#include "command.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "cursor.h"
#include "exec.h"
#include "global.h"
#include "hillfortwindow.h"
#include "kb.h"
#include "kbwin.h"
#include "map_io.h"
#include "misc.h"
#include "mousemgr.h"
#include "philai.h"
#include "recruit.h"
#include "remote.h"
#include "resourcemanager.h"
#include "sacrifice_window.h"
#include "seerhut.h"
#include "soundmgr.h"
#include "swapmgr.h"
#include "textresource.h"
#include "townmgr.h"
#include "tradpost.h"
#include "university_window.h"
#include "winmgr.h"

// The artifact and sign rows point into the corresponding text resources.
DATA(0x00696a18) const TTextResource* AdventureEventText;
DATA(0x00696a1c) const TTextResource* RandomSignText;
DATA(0x00696a2c) const char* gArtifactEvent[kNumArtifacts];
DATA(0x00696c70) const TTextResource* ArtifactEventText;
const int g_randomSignCount = 25;
DATA(0x00696c74) const char* cRandomSignText[g_randomSignCount];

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
    for (int i = 0; i < g_randomSignCount; i++)
        cRandomSignText[i] = RandomSignText->GetText(i);
    return true;
}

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

// The shipyard stores the berth coordinates. The boat stays on the same level.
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

// Each hero can train once at each arena.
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

    TPrimarySkill skill = ePriSkillAttack;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ARENA],
                     NORMAL_DIALOG_CHOOSE_OPTIONAL, -1, -1,
                     RES_PRIMARY_SKILL_ATTACK, 2, RES_PRIMARY_SKILL_DEFENSE, 2,
                     -1, 0, -1, 0);
        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CHOICE_1:
            skill = ePriSkillAttack;
            break;
        case DIALOG_RETURN_CHOICE_2:
            skill = ePriSkillDefense;
            break;
        }
    } else if (current_hero->GetPrimarySkill(ePriSkillAttack)
               > current_hero->GetPrimarySkill(ePriSkillDefense)) {
        skill = ePriSkillDefense;
    }

    current_hero->AdjustPrimarySkill(skill, 2);
    current_hero->SetVisitedArena(cell);
}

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
    current_hero->GiveArtifact(artifact, true, true);
    if (!human_player)
        AI_equip_artifacts(current_hero);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    current_hero->CheckLevel();
}

// Dreamcast loads the artifact inside the human branch. The Mac keeps this
// helper in both the free and skill-restricted pickup paths.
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

// Complete uses fourteen bits for the guard count. Dreamcast used fifteen.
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
                GetArmyName(monster_type),
                GetArmyName(monster_type));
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
    EGameResource resource_type = cell->GetArtifactResourceCost();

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

// Mac retains both skill checks as calls. Complete inlines them.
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

// A custom message takes the place of the guardian list in the prompt.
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
                int i;
                for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
                    if (treasure->Guardians.armies[i] != eCreatureNone)
                        guard_list.Add(treasure->Guardians.armies[i],
                                       treasure->Guardians.numTroops[i], -1);
                }
                long num_armies = guard_list.GetNumArmies();
                first_guard_amount =
                    armyGroup::GetArmySizeName(guard_list.numTroops[0], 2);
                guards = GetArmyName(guard_list.armies[0]);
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
                        guards += GetArmyName(guard_list.armies[i]);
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

void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards);

// Evidence: Dreamcast and Mac compare the vector size and threshold as unsigned.
// An explicit cast prevents expansion at the sixth add_reward call.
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

// Flush a full page here so the next reward can supply its own caption.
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
    show_rewards(text, rewards, TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT);
}

// A single box can grant skills, spells, equipment and creatures as
// well as change morale, luck and resources. The mana change is limited
// to the range 0..999 for the resulting balance. Creatures the army
// cannot accept go to the join dialog for human players.
//
// Dreamcast and Mac keep three separate assignments to amount. SoD 3.1
// at 0x517f30 repeats the ManaBonus reads. The skill and creature loops
// share one signed index in Complete. Explicit comparisons with zero
// inline vector::erase after the spell rewards.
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
        // Dreamcast reads SSLevel directly here and in the spell check below.
        if (!current_hero->SSLevel[skill]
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

    if (BlackBox->ManaBonus) {
        long amount;
        if (BlackBox->ManaBonus + current_hero->mana > 999) {
            amount = 999 - current_hero->mana;
        } else if (BlackBox->ManaBonus + current_hero->mana < 0) {
            amount = -current_hero->mana;
            alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LOSE_MANA_FORMAT],
                                      current_hero->name);
        } else {
            amount = BlackBox->ManaBonus;
            alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_MANA_FORMAT],
                                      current_hero->name);
        }
        if (human_player && amount)
            add_reward(msg, alternate, rewards, RES_MANA, amount);
        current_hero->mana += amount;
        reward_given = true;
    }

    if (BlackBox->MoraleBonus) {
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

    if (BlackBox->LuckBonus) {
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
        if (BlackBox->ResQty[i]) {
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
                               BlackBox->ResQty[i]
                                   - type_dialog_resource::RESOURCE_LOSS_OFFSET);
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
            current_hero->GiveArtifact(artifact, true, true);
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
                    // Mac 0xab3c8 assigns the returned string without a named copy.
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
    // SoD 3.1 at 0x517f30 gives the creature quantity its own slot.
    // Dreamcast reused the mana amount. Complete uses a signed loop test.
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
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
                    GetArmyName(type), current_hero->name);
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
    if (join_dialog_needed) {
        do_monster_join_dialog(current_hero, new_creatures, false);
    }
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
    BlackBoxData* BlackBox = &map->BlackBoxList[cell->event_info.index];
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

// Boarding costs the rest of the turn unless movement is unlimited or
// the hero wears the Admiral's Hat. The hat preserves the fraction left.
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

// The gate checks the same key as the guard but stays in place.
MAC_ADDRESS(0x0abe24, 0x9c)
void advManager::DoEventBorderGate(type_point, NewmapCell* cell,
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

// Dreamcast scopes include only the final call in a separate block.
VA(0x004a1120, 0x1C4)
DC_ADDRESS(0x0922e8, 0xc6)
MAC_ADDRESS(0x0ac3dc, 0x124)
OD_ADDRESS(0x519cf0, 0xc9)
DC_LOC(1355, 17)
void advManager::DoEventCampfire(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    int qty = cell->GetCampfireSize();
    EGameResource resource = cell->GetCampfireResource();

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
        // Dead in retail (never read; SoD 3.1 /Od 0x51a450, unconfirmed in Complete):
        // a short cleared before evaluating the encounter.
        short unused = 0;
        if (AI_value_of_event(current_hero, point) <= 0)
            return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

// Recheck ownership after the fight. Free creatures can join immediately.
// The recruit window handles the higher-level creatures.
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
                    GetArmyName(guard_type));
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
                    GetArmyName(currentGenerator->type[0]));
            break;
        case CREATURE_GENERATOR_4:
            sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_MULTIPLE_FORMAT],
                    generator_name,
                    GetArmyName(currentGenerator->type[0]),
                    GetArmyName(currentGenerator->type[1]),
                    GetArmyName(currentGenerator->type[2]),
                    GetArmyName(currentGenerator->type[3]));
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

// Order spells by descending level, then by name.
class spell_level_order {
public:
    VA(0x004b0000, 0x8A)
    DC_ADDRESS(0x09cdc0, 0x48)
    OD_ADDRESS(0x52b750, 0xa5)
    DC_LOC(1883, 7)
    bool operator()(SpellID first, SpellID second) const
    {
        if (akSpellTraits[first].m_level == akSpellTraits[second].m_level)
            return strcmp(akSpellTraits[first].m_name,
                          akSpellTraits[second].m_name) < 0;
        return akSpellTraits[first].m_level > akSpellTraits[second].m_level;
    }
};

void AI_friendly_hero_meeting(hero* current_hero, hero* second_hero);

// The better Scholar goes first. The recipient's Wisdom also limits the
// spell level each hero can learn.
//
// SoD 3.1 at 0x51b9e0 reads SSLevel directly, sorts both SpellID vectors
// before setting the icon limits and shares i between loops. Complete
// repeats the ownership check at 0x4a2a8c. Testing byte tables against
// zero folds that check and hoists the second read.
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

    // A full dialog, from the better Scholar's point of view. A shorter
    // list gives the other list its spare slots. The text names every spell.
    //
    //     S L L L    S = Scholar
    //     L T T T    L = learned, T = taught

    const int maxIcons = TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT - 1;
    int learnedIconCount = 4;
    int taughtIconCount = 3;
    int i;

    learnedIconCount = max(learnedIconCount, maxIcons - spells_taught.size());
    taughtIconCount = max(taughtIconCount, maxIcons - spells_learned.size());

    if (spells_learned.size() > 0) {
        // The Chinese translation names the teacher before the learned spells.
        // The English message names the teacher after the list.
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
            do_monster_join_dialog(current_hero, current_mine->m_guards, true);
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

VA(0x004a3bc0, 0xDC)
DC_ADDRESS(0x0944d4, 0xc8)
MAC_ADDRESS(0x0b0298, 0x168)
OD_ADDRESS(0x51d290, 0x10b)
DC_LOC(2423, 29)
void advManager::DoEventMysticalGarden(hero* current_hero, NewmapCell* cell,
                                       bool human_player)
{
    // Even an empty garden counts as visited.
    //
    // Evidence: Dreamcast waited for a reward before marking the garden.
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
    THeroID heroID = THeroID(cell->extraInfo);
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

    hero* prisoner = &gpGame->heroPool[heroID];
    gpGame->record_show_hero(prisoner, current_hero->playerOwner, point, false);
    prisoner->playerOwner = current_hero->playerOwner;
    gpGame->heroAllocInfo[heroID] = current_hero->playerOwner;
    gpGame->m_heroPoolMap[heroID][current_hero->playerOwner] = true;
    gpCurPlayer->heroes[gpCurPlayer->numHeroes] = heroID;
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

// Victory clears the guards even if the hero cannot learn the spell.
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
    cell->set_pyramid(false, spell);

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
                GetArmyName(cell->objectIndex));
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
    int amount = cell->custom_resource_info.qty;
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

// Show the icon for the mastery reached after GiveSS. If the hero cannot
// learn the skill or spell, the scholar teaches a primary skill instead.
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
        TSecondarySkill skill = cell->GetScholarSecondarySkill();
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
        TPrimarySkill primary = cell->GetScholarPrimarySkill();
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
    SeaChestRewardTypes reward;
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
        current_hero->GiveArtifact(artifact, true, true);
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
        current_hero->GiveArtifact(artifact, true, true);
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

// A hero with a full backpack receives gold instead of the artifact.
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
            type_artifact artifact(cell->GetSkeletonArtifact());
            if (human_player) {
                sprintf(gText,
                        DATA_COMPGEN(0x00660344, twoWordFormat, "%s %s"),
                        (*AdventureEventText)[ADV_EVENT_TEXT_SKELETON_ARTIFACT_PREFIX],
                        akArtifactTraits[artifact.type].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                             RES_ARTIFACT, artifact.type, -1, 0, -1, 0,
                             -1, 0);
            }
            current_hero->GiveArtifact(artifact, true, true);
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
        cell->SetSkeleton(cell->GetItemId(), false, eArtifactNone);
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
        > current_hero->SSLevel[eSecSkillWisdom] + 2) {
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
    SpellID spell = SpellID(cell->custom_spell_scroll_info.spell);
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
            current_hero->GiveArtifact(artifact, true, true);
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
    current_hero->GiveArtifact(artifact, true, true);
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
    type_artifact scroll(spell);
    if (human_player) {
        sprintf(gText,
                (*AdventureEventText)[ADV_EVENT_TEXT_SPELL_SCROLL_FORMAT],
                akSpellTraits[spell].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, RES_SPELL, spell,
                     -1, 0, -1, 0, -1, 0);
    }
    current_hero->GiveArtifact(scroll, true, true);
    if (!human_player)
        AI_equip_artifacts(current_hero);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// Dead in retail (never read; SoD 3.1 /Od 0x51fb10, unconfirmed in Complete):
// The two stored constants represent the movement and upgrade rewards.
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
    gpGame->SetInfoFlag(TrainingGroundsInfo, giCurPlayer);
    current_hero->CheckLevel();
}

bool AI_choose_resource_or_experience(const hero* current_hero,
                                      EGameResource resource,
                                      int amount, int experience);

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

// Opening a chest can give enough experience for a level. Finish the
// pickup animation before offering the level choices.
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
            current_hero->GiveArtifact(artifact, true, true);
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

// Each hero remembers the trees that have already given a level.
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
        current_hero->GiveArtifact(artifact, true, true);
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
            current_hero->GiveArtifact(type_artifact(reward->Artifact), true,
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
    int winner = CombatMonsterEvent(current_hero, type, &amount,
                                    cell, point,
                                    eCreatureNone, 0, 0,
                                    eCreatureNone, 0, 0);
    cell->monster_info.qty = amount;

    if (winner == COMBAT_WINNER_LEFT) {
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

// Letting a stack flee counts as defeating it for the map objective.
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
                GetArmyName(type));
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

    gpGame->worldMap.monster_defeated(point, current_hero->playerOwner);
    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
            current_hero, point))
        CheckEndGame(0);
}

// Once the hero accepts, resolve any lack of army space before giving
// the reward. Even a stack that does not fit leaves the map.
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
                GetArmyName(iMonType));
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

    gpGame->worldMap.monster_defeated(point, current_hero->playerOwner);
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

// The plural prompt consists of two text rows. Only the second takes
// the number of creatures, their name and the total price.
//
// SoD 3.1 at 0x521160 repeats the human_player test on refusal.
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
            char cTemp[300];
            strcpy(gText, (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_PREFIX]);
            // The Chinese SoD 3.1 game passes numMons instead of 2 (0x52125e);
            // English SoD 3.0, 3.1 and 3.2 pass 2 as Complete does.
            sprintf(cTemp,
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_MANY_FORMAT],
                    numMons, GetArmyName(iMonType, numMons), cost);
            strcat(gText, cTemp);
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

    gpGame->worldMap.monster_defeated(point, current_hero->playerOwner);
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

// Before Armageddon's Blade, the four basic elementals had no upgrades.
//
// Retail bug: When meeting Ice, Energy or Magma Elementals, their base
// forms do not count as kin. See get_dwelling_number.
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

    TTownType alignment = gpGame->get_creature_alignment(creature);
    if (alignment == eTownNeutral) {
        like = eCreatureNone;
    } else {
        like = gpGame->get_upgraded_creature_type(creature);
        if (like == eCreatureNone)
            like = gpGame->get_base_creature_type(creature);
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

// On Easy a human hero gets one extra level of Diplomacy, up to Expert.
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
    int creature_join_value = cell->monster_info.disposition;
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
        diplomacy = min(diplomacy + 1, eMasteryExpert);

    // Let d = creature_join_value - like_modifier - diplomacy.
    //
    //     d > forceModifier       -> fight
    //     otherwise
    //          d <= 1             -> offer to join free
    //      1 < d <= 1 + diplomacy -> offer to join for gold
    //          d >  1 + diplomacy -> no offer
    //
    // Without a deal, a tie with forceModifier or never_flee means combat.

    if (creature_join_value > forceModifier + diplomacy + like_modifier) {
        monsters_fight(current_hero, cell, point, human_player);
        return;
    }

    wantToFight = creature_join_value == forceModifier + diplomacy + like_modifier;
    if (creature_join_value <= diplomacy + like_modifier + 1) {
        if (monsters_join(current_hero, cell, point, wantToFight,
                          human_player)) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                    current_hero, point))
                CheckEndGame(0);
            return;
        }
    } else if (creature_join_value <= diplomacy * 2 + like_modifier + 1) {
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

// The AI values the lesson against one level's experience and trains
// the weaker skill, choosing Attack in a tie. Canceling costs nothing.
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

    TPrimarySkill skill = ePriSkillAttack;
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
            skill = ePriSkillAttack;
            break;
        case DIALOG_RETURN_CHOICE_2:
            skill = ePriSkillDefense;
            break;
        }
    } else {
        int experience = current_hero->GetExperienceIncrement();
        if (AI_choose_resource_or_experience(current_hero, GOLD, 1000,
                                             experience))
            return;
        if (current_hero->GetPrimarySkill(skill)
            > current_hero->GetPrimarySkill(ePriSkillDefense))
            skill = ePriSkillDefense;
    }

    current_hero->AdjustPrimarySkill(skill, 1);
    current_hero->WarSchoolFlags |= 1 << cell->extraInfo;
    gpCurPlayer->resources[GOLD] -= 1000;
}

// The AI skips a tomb its team has opened or a reward it cannot carry.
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
        current_hero->GiveArtifact(artifact, true, true);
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
    TSecondarySkill skill = cell->get_witch_skill();

    cell->SetCellVisited(current_hero->playerOwner);
    gpGame->SetInfoFlag(WitchHutInfo, giCurPlayer);
    if (skill == eSecSkillNone) {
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
        // Skip the first three frames. The basic icon comes first for each skill.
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

// Complete indexes a 214-entry jump table by object type minus two.
// Its five unwind states cover the sacrifice, hill fort, thieves' guild,
// university and war factory windows in that order.
//
// Dreamcast retains the event helpers, the cell lookup in the Eye of the
// Magi scan, the AI-first university branch and the GetTeam call inside
// SetInfoFlag. Forcing GetTeam inline also changes its own body.
//
// VC6 saves bodies of cost 174 for inlining but skips those at 176.
// Dreamcast gives the four primary-skill handlers a braced else clause.
// Campfire braces only the last call and returns an EGameResource from
// GetCampfireResource. These forms leave all five handlers out of line.
VA(0x004a84f0, 0x2542)
DC_ADDRESS(0x09824c, 0x1870)
MAC_ADDRESS(0x0b5b24, 0x1f6c)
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
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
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
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else if (gpCurPlayer->resources[GOLD] < 1000) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_CARTOGRAPHER_NO_GOLD],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            switch (cell->objectIndex) {
            case CARTOGRAPHER_WATER:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_WATER],
                             NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case CARTOGRAPHER_LAND:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_LAND],
                             NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            case CARTOGRAPHER_UNDERGROUND:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_UNDERGROUND],
                             NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                gpCurPlayer->resources[GOLD] -= 1000;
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
                             hero::HERO_FLAG_EMPTY_DERELICT_SHIP, point);
        break;
    case DRAGON_CITY:
        do_event_dragon_city(current_hero, cell, point, human_player);
        break;
    case BORDER_GATE:
        DoEventBorderGate(point, cell, human_player);
        break;
    case FREELANCERS_GUILD:
        if (!human_player)
            break;
        DoFreelancersGuild(current_hero);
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
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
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
            gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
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
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gbRemoteOn && pDPlay
            && giCurPlayer == gpGame->GetLocalPlayerGamePos()) {
            CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
            if (handler)
                handler->SetInPopup(false);
        }
        type_point old_origin = map_origin;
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
                            map_origin.x = x - HERO_VIEW_TILE_X;
                            map_origin.y = y - HERO_VIEW_TILE_Y;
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
        map_origin = old_origin;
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
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
                             NORMAL_DIALOG_DEFAULT,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                ViewPuzzle();
            } else {
                ComputeUALoc(current_hero->playerOwner);
            }
        } else if (human_player) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_OBELISK_VISITED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;
    case OBSERVATORY:
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_OBSERVATORY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
                             NORMAL_DIALOG_DEFAULT,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                NormalDialog(cRandomSignText[point.x % g_randomSignCount],
                             NORMAL_DIALOG_DEFAULT,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case SCHOLAR:
        DoEventScholar(current_hero, cell, point, human_player);
        break;
    case SEA_CHEST:
        DoEventSeaChest(current_hero, cell, point, human_player);
        break;
    case SEER: {
        TSeerHut& seerHut = map->SeerHutList[cell->extraInfo];
        seerHut.do_event(current_hero, human_player);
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
                             hero::HERO_FLAG_EMPTY_SEPULCHER, point);
        break;
    case SHIPWRECK:
        do_event_undead_lair(current_hero, cell,
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_PROMPT],
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_EMPTY],
                             (*AdventureEventText)[
                                 ADV_EVENT_TEXT_SHIPWRECK_TREASURE],
                             hero::HERO_FLAG_EMPTY_SHIPWRECK, point);
        break;
    case SHIPWRECK_SURVIVOR:
        DoEventSurvivor(current_hero, cell, point, human_player);
        break;
    case SHIPYARD:
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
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
                             NORMAL_DIALOG_DEFAULT,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            } else {
                NormalDialog(cRandomSignText[point.x % g_randomSignCount],
                             NORMAL_DIALOG_DEFAULT,
                             -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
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
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_THIEVES_DEN],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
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
        if (exit_point.x == NO_MAP_COORDINATE) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_SUBTERRANEAN_BLOCKED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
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
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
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

// The anchor is the bottom-right tile. Walk left and up from it, skipping
// the part of the footprint outside the map. A tile may still contain
// other objects after this one is removed.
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
    long town_id = gpGame->GetTownId(point.x, point.y, point.z);
    town* thisTown = gpGame->GetTown(town_id);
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
        if (winner == COMBAT_WINNER_LEFT) {
            thisTown->garrisonHero = eHeroNone;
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
            thisTown->garrisonHero = eHeroNone;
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
        // Evidence: Mac uses channel 2 here. Windows uses 3.
        launch_sample(sample_name.c_str(), -1, 3);
}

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

// Dreamcast keeps the unused char* argument and stores each resource
// count in resource.m_qualifier before formatting it. Reading the guard
// slot directly lets VC6 expand the separator append. Mac 0xb906c keeps
// the two append sites distinct. Testing size() > 0 preserves the shift
// after the artifacts where != 0 produces a mask test.
VA(0x004abdc0, 0x6D0)
DC_ADDRESS(0x09a898, 0x532)
MAC_ADDRESS(0x0b8ca8, 0x618)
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
    if (winner != COMBAT_WINNER_LEFT)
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
                resource.resource = EGameResource(i);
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

        // Complete's unwind table at 0x64c8e0 keeps reward_text alive
        // while it constructs the temporary on the right.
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
        who->GiveArtifact(artifact, true, true);
    }

    for (i = 0; i <= GOLD; i++)
        who->GiveResource(i, bank.resources[i]);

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

// SoD 3.1 at 0x526fd0 reuses i for the roll and loops, keeps the
// weighted army value in a separate long and divides directly as on
// Mac at 0xb95e8. Dreamcast records a double ratio. Grouping the
// dividend puts the x87 load before the divisor conversion in Complete.
VA(0x004ac580, 0x3A7)
DC_ADDRESS(0x09af34, 0x480)
MAC_ADDRESS(0x0b9480, 0xb98)
DC_LOC(5851, 153)
int advManager::CombatMonsterEvent(hero* who, TCreatureType monType, int* numMons,
                                   NewmapCell* eventCell, type_point point,
                                   TCreatureType monType2, int numMons2,
                                   int numGroups2, TCreatureType monType3,
                                   int numMons3, int numGroups3)
{
    // The number of monster stacks, before the random step below, from
    // the hero's army value over the monsters':
    //
    //   ratio    < 0.5  < 0.67  < 1  < 1.5  < 2  otherwise
    //   stacks     7      6      5     4     3      2
    //
    // The bound for n stacks is (7 - n) / 2 up to five stacks and
    // 2 / (n - 3) from five up, so the bounds for n and 10 - n are
    // reciprocal. The loop stops at three stacks and never reads the
    // first entry, 3.0.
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
    DemobilizeCurrHero(false, true);

    const int event_seed = point.x * 0x3c907 + point.y * 0x4386d
                           + point.z * 0x4bb5f + 0x25ea7;
    SRand(event_seed);

    int numGroups;
    int combatValue = *numMons * akCreatureTypeTraits[monType].AI_value;
    long heroValue;
    double ratio;
    if (monType2 != eCreatureNone)
        combatValue += numMons2 * akCreatureTypeTraits[monType2].AI_value;
    if (monType3 != eCreatureNone)
        combatValue += numMons3 * akCreatureTypeTraits[monType3].AI_value;

    // Dead in retail (never read; SoD 3.1 /Od 0x5270c9, unconfirmed in Complete):
    // the hero's army value weighted by primary skills; the game
    // still calls both getters.
    heroValue = who->heroArmy.get_AI_value()
        * (who->get_primary_skill_total() + 40) / 40;
    ratio = (static_cast<double>(who->heroArmy.get_AI_value())) / combatValue;

    for (numGroups = armyGroup::ARMY_GROUP_SLOT_COUNT; numGroups > 2; numGroups--) {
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

    // Dreamcast and Mac 0xb9990 call SRandom. Windows folds both
    // random functions at 0x50b230.
    if (gpGame->is_base_creature_type(monType)
        && numGroups > 1
        && monType2 == eCreatureNone
        && monType3 == eCreatureNone
        && SRandom(1, 100) <= 50)
        army_group.armies[firstSlot + numGroups / 2]
            = gpGame->get_upgraded_creature_type(monType);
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
        // Each output slot picks an input slot. For a pyramid fight with
        // three stacks of Gold Golems and two stacks of Diamond Golems,
        // reorder_map[3][0] spreads the defenders across seven slots.
        //
        //     slot      0   1   2   3   4   5   6
        //     before   G14 G13 G13 D10 D10  .   .
        //     pick      3   0   4   1   5   2   6
        //     after    D10 G14 D10 G13  .  G13  .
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

// Save the owner before Deallocate releases the hero.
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
    // Evidence: Mac uses channel 2 here. Windows uses 3.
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
    combatInitMsg.receive(netMsg);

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

// SendHeroTownData and ReceiveHeroTownData exchange the combat setup
// in the current save format. The packet carries no older version field.
//
// The two serializers occupy slots 0 and 1 of vtable 0x63e508.
VA(0x004ad1f0, 0x148)
MAC_ADDRESS(0x0ba8b4, 0x290)
OD_ADDRESS(0x528090, 0x181)
bool CCombatInitMsg::read(TAbstractFile* infile)
{
    infile->read(&m_point, sizeof(m_point));
    m_leftHero = read_char(infile) != 0;
    m_rightTown = read_char(infile) != 0;
    m_rightHero = read_char(infile) != 0;
    m_seed = read_long(infile);
    m_winner = read_char(infile);
    m_retreatWin = read_char(infile) != 0;
    m_combatSurrender = read_char(infile) != 0;
    m_leftOwner = read_char(infile);
    m_leftGold = read_long(infile);
    m_rightOwner = read_char(infile);
    m_rightGold = read_long(infile);

    m_leftArmyGroup.load(infile);
    m_rightArmyGroup.load(infile);
    m_town.load(infile, game::SavedGameVersion);
    m_leftHeroData.load(infile, game::SavedGameVersion);
    m_rightHeroData.load(infile, game::SavedGameVersion);
    return true;
}

// SoD 3.1 at 0x528280 saves each part directly to the message.
// The jump table positions 2579, 3896 and 6733 support non-const
// write methods here and in the two selection-window overrides.
VA(0x004ad340, 0x126)
MAC_ADDRESS(0x0bab44, 0x228)
bool CCombatInitMsg::write(TAbstractFile* outfile)
{
    outfile->write(&m_point, sizeof(m_point));
    write_char(outfile, m_leftHero);
    write_char(outfile, m_rightTown);
    write_char(outfile, m_rightHero);
    write_long(outfile, m_seed);
    write_char(outfile, m_winner);
    write_char(outfile, m_retreatWin);
    write_char(outfile, m_combatSurrender);
    write_char(outfile, m_leftOwner);
    write_long(outfile, m_leftGold);
    write_char(outfile, m_rightOwner);
    write_long(outfile, m_rightGold);

    m_leftArmyGroup.save(outfile);
    m_rightArmyGroup.save(outfile);
    m_town.save(outfile);
    m_leftHeroData.save(outfile);
    m_rightHeroData.save(outfile);
    return true;
}

// Pause the clock during combat. Solo play temporarily gives the local
// player control of the battle.
class CTurnDurationPause {
public:
    DC_ADDRESS(0x09ce40, 0x70)
    DC_LOC(6248, 11)
    CTurnDurationPause()
    {
        g_turnDuration.Pause();
        if (gbGoSolo) {
            gpGame->player[giSoloPos].isLocal = true;
            gpGame->player[giSoloPos].isHuman = true;
        }
    }

    VA(0x004ae9b0, 0x50)
    DC_ADDRESS(0x09ceb0, 0x74)
    MAC_ADDRESS(0x0bc600, 0xc0)
    OD_ADDRESS(0x5295a0, 0x69)
    DC_LOC(6261, 9)
    ~CTurnDurationPause()
    {
        g_turnDuration.Resume();
        if (gbGoSolo && giCurPlayer == giSoloPos) {
            gpGame->player[giSoloPos].isLocal = false;
            gpGame->player[giSoloPos].isHuman = false;
        }
    }
};

// Quick combat resolves locally. In a network battle the other player
// may send back the result. Close the waiting dialog before joining the
// normal victory and defeat handling at combatFinished.
//
// Evidence: Dreamcast 0x9bd66 branches to the common exit after destroying the
// dialog. Dreamcast frees a separate message. Mac 0xbb1a0 and Complete
// store the payload in the dialog itself. Both exits destroy its members.
//
// Evidence: Dreamcast and Mac use Random for the default seed and SRandom for
// the pickup sample. Dreamcast reads both Tactics levels directly.
// SoD 3.1 at 0x528470 keeps the remote result in a signed byte and
// uses operator[] for all six text lookups.
//
// Evidence: The quick draw test, separate solo-seat stores and unbraced single
// statements affect which HeroLoses and town cleanup calls VC6 expands.
// See docs/reference/od-structure.md for the surviving local scopes.
VA(0x004ad470, 0x1531)
DC_ADDRESS(0x09b970, 0x9ec)
MAC_ADDRESS(0x0bad6c, 0x1770)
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
            result = COMBAT_WINNER_LEFT;
        else
            result = COMBAT_WINNER_RIGHT;
        int iWinner = result;
        // Dead in retail (never reached; SoD 3.1 /Od 0x528614, unconfirmed in Complete):
        // AI_quick_combat gives one side the victory, so this path cannot draw.
        if (iWinner == COMBAT_WINNER_NONE) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                    iLeftPlayer, rightHero)
                || gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                       iRightPlayer, leftHero))
                CheckEndGame(0);
        } else {
            if (iWinner == COMBAT_WINNER_LEFT) {
                loser = rightHero;
                winning_player = iLeftPlayer;
            } else if (iWinner == COMBAT_WINNER_RIGHT) {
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
                signed char iWinner;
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
                                        &iWinner, &gbRetreatWin,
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
                    gpCombatManager->winner = iWinner;
                } else {
                    gpCombatManager->winner = COMBAT_WINNER_LEFT;
                }
                goto combatFinished;
            }
        } else if (!gpGame->IsLocalHuman(iLeftPlayer)) {
            bShowIt = 1;
            gpGame->TurnOffAIMusic();
            const char* target;
            char sText[256];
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
    int winning_player;
    int iWinner = gpCombatManager->winner;
    if (iWinner != COMBAT_WINNER_LEFT)
        gpGame->worldMap.hero_defeated(leftHero->id, iRightPlayer);
    if (iWinner != COMBAT_WINNER_RIGHT) {
        if (rightHero)
            gpGame->worldMap.hero_defeated(rightHero->id, iLeftPlayer);
        else
            gpGame->worldMap.monster_defeated(point, iLeftPlayer);
    }
    if (iWinner == COMBAT_WINNER_NONE) {
        if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                iLeftPlayer, rightHero)
            || gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                   iRightPlayer, leftHero))
            CheckEndGame(0);
    } else {
        if (iWinner == COMBAT_WINNER_LEFT) {
            loser = rightHero;
            winning_player = iLeftPlayer;
        } else if (iWinner == COMBAT_WINNER_RIGHT) {
            loser = leftHero;
            winning_player = iRightPlayer;
        }
        gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
            winning_player, loser);
    }

    if (gpCombatManager->SkeletonsCreated > 0 && iWinner == COMBAT_WINNER_LEFT
        && gpGame->IsLocalHuman(iLeftPlayer)) {
        sprintf(gText, "pickup%02d.82M", SRandom(1, 7));
        SAMPLE2 sample = LoadPlaySample(gText);
        if (gpCombatManager->SkeletonsCreated == 1) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_NECROMANCY_RAISE_ONE_FORMAT],
                    GetArmyName(gpCombatManager->skeleton_type, 1));
        } else {
            sprintf(gText, (*GameText)[GENERAL_TEXT_NECROMANCY_RAISE_MANY_FORMAT],
                    gpCombatManager->SkeletonsCreated,
                    GetArmyName(gpCombatManager->skeleton_type));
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
                HeroLoses(rightHero, FIZZLE_SOUND_KILL_FADE);
            break;
        case COMBAT_WINNER_RIGHT:
            HeroLoses(leftHero, FIZZLE_SOUND_KILL_FADE);
            break;
        case COMBAT_WINNER_NONE:
            HeroLoses(leftHero, FIZZLE_SOUND_KILL_FADE);
            if (rightTown && rightHero
                && rightTown->garrisonHero == rightHero->id)
                HeroLoses(rightHero, -1);
            else
                HeroLoses(rightHero, FIZZLE_SOUND_KILL_FADE);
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
    // Dead in retail (never read; SoD 3.1 /Od 0x529a76, unconfirmed in Complete):
    // a word cleared after constructing the message.
    int unused = 0;

    msg.m_point = point;
    msg.m_leftHero = leftHero != NULL;
    msg.m_rightHero = rightHero != NULL;
    msg.m_rightTown = rightTown != NULL;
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

    result = msg.transmit(toWhoNetPos, false, true);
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
    bLeftHero = pCombatInitMsg->m_leftHero;
    hasRightTown = pCombatInitMsg->m_rightTown;
    hasRightHero = pCombatInitMsg->m_rightHero;
    *iSeed = pCombatInitMsg->m_seed;
    *iWinner = pCombatInitMsg->m_winner;
    *bRetreatWin = pCombatInitMsg->m_retreatWin;
    *bCombatSurrender = pCombatInitMsg->m_combatSurrender;

    // Retail bug: Both tests skip player zero, even when the sender
    // included that player's gold in the combat message.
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


VA_COMPGEN(0x004b00b0, 0x294, STD_SORT, SpellID_spell_level_order)

VA_COMPGEN(0x004afcb0, 0x350, STD_SORT_0, SpellID_spell_level_order)

VA_COMPGEN(0x004b0400, 0x123, STD_UNGUARDED_PARTITION, SpellID_spell_level_order)

VA_COMPGEN(0x004b0350, 0xAB, STD_UNGUARDED_INSERT, SpellID_spell_level_order)

VA_COMPGEN(0x004ad130, 0xB4, IMPLICIT_DTOR, ccombatinitmsg)
MAC_COMPGEN_ADDRESS(0x0ba7cc, 0x90, IMPLICIT_DTOR, ccombatinitmsg)

VA_COMPGEN(0x004aeb00, 0x4B, IMPLICIT_DTOR, clevelpickwaitdlg)
MAC_COMPGEN_ADDRESS(0x0bc4dc, 0x6c, IMPLICIT_DTOR, clevelpickwaitdlg)

VA_COMPGEN(0x004af550, 0x2A5, VECTOR_INSERT, string)

VA_COMPGEN(0x004afb40, 0x167, STD_CONSTRUCT, string)

VA_COMPGEN(0x004af2c0, 0x6B, VECTOR_DTOR, string)

VA_COMPGEN(0x004af330, 0x13, VECTOR_SIZE, type_dialog_resource)

VA_COMPGEN(0x0054cba0, 0x1C5, VECTOR_INSERT, type_dialog_resource)

VA_COMPGEN(0x004ad0e0, 0x4A, IMPLICIT_DTOR, town)
MAC_COMPGEN_ADDRESS(0x0ba85c, 0x58, IMPLICIT_DTOR, town)

VA_COMPGEN(0x004aea00, 0xFD, IMPLICIT_DTOR, CWaitForRemoteBattleDlg)
MAC_COMPGEN_ADDRESS(0x0bc548, 0xb8, IMPLICIT_DTOR, CWaitForRemoteBattleDlg)
