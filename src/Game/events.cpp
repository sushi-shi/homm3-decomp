#include "text.h"
#include "includes.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

#include "events.h"

#include "advmgr.h"
#include "advmgr_objects.h"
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
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"
#include "tradpost.h"
#include "university_window.h"
#include "winmgr.h"

const TTextResource* AdventureEventText;
const TTextResource* RandomSignText;
const char* gArtifactEvent[kNumArtifacts];
const TTextResource* ArtifactEventText;
const char* cRandomSignText[25];

bool InitializeAdventureEventText()
{
    AdventureEventText = ResourceManager::GetText(
        "advevent.txt");
    if (!AdventureEventText)
        return false;
    return true;
}

bool InitializeArtifactEventText()
{
    ArtifactEventText = ResourceManager::GetText(
        "artevent.txt");
    if (!ArtifactEventText)
        return false;
    for (int i = 0; i < kNumArtifacts; i++)
        gArtifactEvent[i] = ArtifactEventText->GetText(i);
    return true;
}

bool InitializeRandomSignText()
{
    RandomSignText = ResourceManager::GetText(
        "randsign.txt");
    if (!RandomSignText)
        return false;
    for (int i = 0; i < 25; i++)
        cRandomSignText[i] = RandomSignText->GetText(i);
    return true;
}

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

    const int noBoatPosition = 0xff;
    if (boat_point.x == noBoatPosition) {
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
        return;
    }

    NewmapCell* boatCell = gpGame->get_cell(boat_point);

    if (boatCell->is_trigger
        && (boatCell->type == BOAT || boatCell->type == HERO
            || gpGame->GetBoatsBuilt() >= MAX_BUILT_BOATS)) {
        NormalDialog((*GameText)[GENERAL_TEXT_BOAT_BUILD_BLOCKED],
                     NORMAL_DIALOG_DEFAULT, 208, 40, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        return;
    }

    if (gpGame->player[giCurPlayer].resources[GOLD] < 1000
        || gpGame->player[giCurPlayer].resources[WOOD] < 10) {
        NormalDialog((*GameText)[GENERAL_TEXT_BOAT_PURCHASE_CANNOT_AFFORD],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    DoShipyard(0);
    if (gpWindowManager->dialogReturn == DIALOG_RETURN_OK
        && gpGame->CreateBoat(
               cell->shipyard_info.boatX,
               cell->shipyard_info.boatY,
               point.z, giCurPlayer, false, 1) != -1) {
        gpGame->player[giCurPlayer].resources[GOLD] -= 1000;
        gpGame->player[giCurPlayer].resources[WOOD] -= 10;
    }
}

void advManager::DoEventAnchor(hero* current_hero, bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_IN_BOAT) {
        current_hero->flags &= ~hero::HERO_FLAG_IN_BOAT;
        if (!(current_hero->flags & hero::HERO_FLAG_CHEAT_MOVEMENT)) {
            if (current_hero->IsWieldingArtifact(eArtifactAdmiralsHat)) {
                int oldMaxMovePoints = current_hero->maxMobility;
                int oldMovePoints = current_hero->currMobility;
                int newMaxMovePoints = current_hero->GetMobility(false);
                current_hero->maxMobility = newMaxMovePoints;
                current_hero->currMobility =
                    newMaxMovePoints * oldMovePoints / oldMaxMovePoints;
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

void advManager::EventSound(NewmapCell* cell)
{
    EventSound(cell->type, cell->extraInfo);
}

// That is the strongest single check on the ordering the ADV_EVENT_TEXT
// enum rests on.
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

void AI_equip_artifacts(hero* currentHero);

long AI_value_of_event(const hero* current_hero, type_point point);

// It takes the POINT, not the cell, and re-fetches through GetCell.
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

    if (CombatMonsterEvent(current_hero, monster_type, &amount, cell, point,
                           eCreatureNone, 0, 0,
                           eCreatureNone, 0, 0))
        return;

    current_hero->CheckLevel();
    if (human_player) {
        sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_CUSTOM_GUARDED_REWARD_FORMAT],
                akArtifactTraits[artifact].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_ARTIFACT, artifact, -1, 0, -1, 0, -1, 0);
    }
    GiveArtifact(current_hero, point, human_player);
}

void advManager::PayForArtifact(hero* current_hero, NewmapCell* cell,
                                type_point point, const char* dialog_text,
                                short gold_cost, short resource_cost,
                                bool human_player)
{
    int resource_type = cell->GetArtifactResourceCost();

    if (human_player) {
        short artifact = cell->GetArtifactIndex();
        if (resource_cost > 0) {
            char resource_name[50];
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
    if (resources[GOLD] < gold_cost ||
        resources[resource_type] < resource_cost) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_CANNOT_AFFORD],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    resources[GOLD] -= gold_cost;
    resources[resource_type] -= resource_cost;
    GiveArtifact(current_hero, point, human_player);
}

TreasureData* advManager::get_treasure_data(NewmapCell* cell) const
{
    return &map->CustomTreasureList[(cell->extraInfo >> 19) & 0xfff];
}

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
                    for (int i = 1; i < num_armies; i++) {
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

        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &treasure->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_CUSTOM_GUARDED_REWARD_FORMAT],
                    akArtifactTraits[artifactId].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_ARTIFACT, artifactId, -1, 0, -1, 0, -1, 0);
        }
        GiveArtifact(current_hero, point, human_player);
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

// Its success arm calls DoEventFreeArtifact and its refusal names a short
// artifact.
void advManager::DoArtifactSkillRequirement(
    hero* current_hero, NewmapCell* cell, type_point point,
    TSecondarySkill skill, const char* dialog_text, bool human_player)
{
    if (current_hero->get_secondary_skill(skill)) {
        DoEventFreeArtifact(current_hero, cell, point, human_player);
    } else if (human_player) {
        short artifact = cell->GetArtifactIndex();
        sprintf(gText, dialog_text, akArtifactTraits[artifact].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                     -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

// This is the ordinary artifact event dispatcher. DoEventFreeArtifact
// loads its artifact inside the human-player block.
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

// The two joiner reports GiveBlackBoxReward's creature tail needs before
// their own consumers further down declare them. Both declarations
// repeat verbatim at the monsters_* family below.
void AI_join_decision(hero* current_hero, TCreatureType creature,
                    short amount);
void do_monster_join_dialog(hero* inHero, armyGroup* monsters, int flag);

static void show_rewards(std::string& text,
                        std::vector<type_dialog_resource>& rewards,
                        long threshold)
{
    if (rewards.size() >= threshold) {
        extended_dialog(text.c_str(), rewards, -1, -1, 0);
        text = "";
        rewards.clear();
    }
}

// Ordinary static add_reward owns push_back, the empty-text assignment,
// and show_rewards(..., 8).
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

bool advManager::GiveBlackBoxReward(const char* text, hero* current_hero,
    NewmapCell* cell, type_point point, bool human_player,
    BlackBoxData* BlackBox)
{
    long experience_gained = 0;
    bool reward_given = false;
    std::string msg(text);
    std::string alternate;
    std::vector<type_dialog_resource> rewards;
    int i;
    alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_REWARD_FORMAT],
                              current_hero->name);

    if (BlackBox->ExperienceBonus > 0) {
        experience_gained = current_hero->GetExperienceBonusFactor()
              * BlackBox->ExperienceBonus;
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
        if (!skillGiven)
            continue;
        if (human_player)
            add_reward(msg, alternate, rewards, RES_SECONDARY_SKILL,
                       skill * 3 + level + 2);
        reward_given = true;
    }

    long amount = BlackBox->ManaBonus;
    if (amount != 0) {
        if (current_hero->mana + amount > 999) {
            amount = 999 - current_hero->mana;
        } else if (current_hero->mana + amount < 0) {
            amount = -current_hero->mana;
            alternate = format_string(AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LOSE_MANA_FORMAT),
                                      current_hero->name);
        } else {
            alternate = format_string(AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_MANA_FORMAT),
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
                    AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LOSE_MORALE_FORMAT),
                    current_hero->name), rewards, RES_BAD_MORALE,
                           BlackBox->MoraleBonus);
            } else {
                add_reward(msg, format_string(
                    AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_MORALE_FORMAT),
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
                    AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LOSE_LUCK_FORMAT),
                    current_hero->name), rewards, RES_BAD_LUCK,
                           BlackBox->LuckBonus);
            } else {
                add_reward(msg, format_string(
                    AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_LUCK_FORMAT),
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
                        AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_TREASURE_FORMAT),
                        current_hero->name), rewards, EGameResource(i),
                               BlackBox->ResQty[i]);
                else
                    add_reward(msg, format_string(
                        AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LOSE_TREASURE_FORMAT),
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
                    AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_GAIN_TREASURE_FORMAT),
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
                    if (rewards.size() > 0) {
                        msg = format_string(
                            AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELLS_FORMAT),
                            current_hero->name);
                    }
                    add_reward(msg, format_string(
                        AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELL_FORMAT),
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
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        // Read the creature enum view and pass it directly to the typed
        // AI boundary; legacy Add/GetArmyName accept its int value.
        TCreatureType type = new_creatures.armies[i];
        amount = new_creatures.numTroops[i];
        if (type == eCreatureNone)
            continue;
        if (human_player) {
            if (amount == 1)
                alternate = format_string(
                    AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_CREATURE_JOINS_FORMAT),
                    GetArmyName(type, 1), current_hero->name);
            else
                alternate = format_string(
                    AdventureEventText->GetText(ADV_EVENT_TEXT_BLACK_BOX_CREATURES_JOIN_FORMAT),
                    GetArmyName(type, 2), current_hero->name);
            add_reward(msg, alternate, rewards, RES_MONSTER,
                       MAKELONG(type, amount));
        }
        if (current_hero->heroArmy.Add(type, amount, -1)) {
            new_creatures.Dismiss(i);
        } else if (human_player) {
            join_dialog_needed = true;
        } else {
            AI_join_decision(current_hero, type, amount);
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

BlackBoxData* advManager::get_black_box(const ExtraInfoUnion* cell) const
{
    unsigned index = cell->black_box_info.index;
    return &map->BlackBoxList[index];
}

void advManager::DoEventBlackBox(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    BlackBoxData* BlackBox = cell->get_black_box();

    if (human_player) {
        if (strlen(BlackBox->Message.c_str()) != 0)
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

void advManager::HandleMapEvent(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    unsigned index = cell->extraInfo & 0x3ff;
    BlackBoxData* BlackBox = &map->BlackBoxList[index];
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

    if (cell->extraInfo & 0x80000) {
        cell->cellFlags &= 0xefff;
        cell->extraInfo = 0;
        cell->type = NOTHING;
    }
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(0);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);
}

// The movement rewrite is skipped for a hero under the unlimited-movement
// cheat (HERO_FLAG_CHEAT_MOVEMENT). Without the Admiral's Hat (artifact
// 0x88) the remainder is simply zeroed - boarding costs the rest of the
// turn.
void advManager::DoEventBoat(hero* current_hero, NewmapCell* cell)
{
    boat* heroBoat = gpGame->GetBoat(cell->extraInfo);

    heroBoat->restore_cell();
    current_hero->flags |= hero::HERO_FLAG_IN_BOAT;
    current_hero->flightLevel = eMasteryInvalid;
    current_hero->waterWalkLevel = eMasteryInvalid;
    if (!(current_hero->flags & hero::HERO_FLAG_CHEAT_MOVEMENT)) {
        if (current_hero->IsWieldingArtifact(eArtifactAdmiralsHat)) {
            int oldMaxMovePoints = current_hero->maxMobility;
            int oldMovePoints = current_hero->currMobility;
            int newMaxMovePoints = current_hero->GetMobility(true);
            current_hero->maxMobility = newMaxMovePoints;
            current_hero->currMobility =
                newMaxMovePoints * oldMovePoints / oldMaxMovePoints;
        } else {
            current_hero->currMobility = 0;
        }
        advWindow->UpdateHeroLocator(-1, true, true);
    }

    heroBoat->occupying_hero = current_hero->id;
    heroBoat->occupied = 1;
    char owner = current_hero->playerOwner;
    heroBoat->playerOwner = owner;
    if (gpGame->IsLocalHuman(owner)) {
        cursorType = BOAT;
        cursorDirection = heroBoat->facing;
        cursorBaseFrame = 0;
        cursorSequence = heroBoat->GetStandSequence();
        cursorVisible = true;
        CompleteDraw(false);
        UpdateScreen(0, 0);
    }
}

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

void advManager::DoEventIdol(hero* current_hero, NewmapCell* cell,
                             bool human_player)
{
    if (!(current_hero->flags & hero::HERO_FLAG_IDOL_LUCK)
        && !(current_hero->flags & hero::HERO_FLAG_IDOL_MORALE)) {
        unsigned short day = gpGame->day;
        if (day == DAY_OF_WEEK_SUNDAY) {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_IDOL],
                             NORMAL_DIALOG_DEFAULT, -1, -1, RES_GOOD_LUCK, 0,
                             RES_GOOD_MORALE, 0, -1, 0, -1, 0);
            current_hero->luckBonus++;
            current_hero->moraleBonus++;
            current_hero->flags |=
                hero::HERO_FLAG_IDOL_LUCK | hero::HERO_FLAG_IDOL_MORALE;
        } else if (day & 1) {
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
        game* g = gpGame;
        g->SetInfoFlag(IdolOfFortuneInfo, giCurPlayer);
    } else if (human_player) {
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_IDOL_VISITED],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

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

void advManager::DoEventCreatureBank(hero* current_hero, NewmapCell* cell,
                                     type_point point, bool human_player)
{
    std::string name = const_creature_bank_traits[cell->objectIndex].m_name;
    std::string dialog_text;

    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->extraInfo & 0x2000000) {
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
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

void advManager::DoEventCreatureGenerator(hero* current_hero, NewmapCell* cell,
                                          type_point point, bool human_player)
{
    TAdventureObjectType generator_count = cell->type;
    int index = cell->objectIndex;
    const char* generator_name;
    if (generator_count == CREATURE_GENERATOR_1)
        generator_name = gCreatureGenerator1Names[index];
    else
        generator_name = gCreatureGenerator4Names[index];

    int generatorId = gpGame->GetGeneratorId(point.x, point.y, point.z);
    generator& currentGenerator = gpGame->generatorPool[generatorId];

    if (!gpGame->OnSameTeam(currentGenerator.get_owner(), giCurPlayer)) {
        if (currentGenerator.guards.HasCreatures()) {
            if (human_player) {
                std::string prompt;
                int i;
                for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
                    if (currentGenerator.guards.armies[i] != eCreatureNone)
                        break;
                }
                TCreatureType guard_type = currentGenerator.guards.armies[i];
                long guard_qty = currentGenerator.guards.get_creature_total();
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
                         &currentGenerator.guards, -1, true, false))
                return;
        }
    }
    if (!gpGame->OnSameTeam(currentGenerator.get_owner(),
                            giCurPlayer))
        gpGame->ClaimGenerator(generatorId, giCurPlayer);

    if (human_player) {
        if (generator_count != CREATURE_GENERATOR_1) {
            if (generator_count == CREATURE_GENERATOR_4) {
                sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_MULTIPLE_FORMAT],
                        generator_name,
                        GetArmyName(currentGenerator.type[0], 2),
                        GetArmyName(currentGenerator.type[1], 2),
                        GetArmyName(currentGenerator.type[2], 2),
                        GetArmyName(currentGenerator.type[3], 2));
            }
        } else {
            sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_ONE_FORMAT],
                    generator_name,
                    GetArmyName(currentGenerator.type[0], 2));
        }
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0,
                     -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;

        if (currentGenerator.get_owner() == giCurPlayer) {
            bool canRecruit = false;
            std::string result;
            for (int i = 0; i < 4; i++) {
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
                } else if (!current_hero->heroArmy.Add(
                               creature, currentGenerator.population[i],
                               -1)) {
                    result += format_string((*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                        GetArmyName(creature,
                                    currentGenerator.population[i]));
                } else {
                    result += format_string((*GameText)[GENERAL_TEXT_CREATURES_JOIN_FORMAT],
                        currentGenerator.population[i],
                        GetArmyName(creature,
                                    currentGenerator.population[i]));
                    currentGenerator.population[i] = 0;
                }
            }

            if (result.length() > 0)
                NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1,
                             -1, 0, -1, 0, -1, 0, -1, 0);
            if (!canRecruit)
                return;
        }
        GeneratorEvent(current_hero, cell, point);
    } else {
        if (currentGenerator.get_owner() == giCurPlayer
            || currentGenerator.get_owner() < 0)
            AI_PurchaseCreatures(current_hero, &currentGenerator);
    }
}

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

void advManager::do_event_dragon_city(hero* current_hero, NewmapCell* cell,
                                   type_point point, bool human_player)
{
    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->creature_bank_info.empty) {
        if (human_player) {
            NormalDialog((*GameText)[GENERAL_TEXT_DRAGON_CITY_EMPTIED],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
            return;
        }
    } else if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_DRAGON_CITY_PROMPT],
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    }

    if (!human_player && AI_value_of_event(current_hero, point) <= 0)
        return;
    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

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

void advManager::DoEventFountain(hero* current_hero, ExtraInfoUnion* cell,
                                 bool human_player)
{
    cell->SetCellVisited(current_hero->playerOwner);
    if ((current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
        || (current_hero->flags
            & (hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1
               | hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2
               | hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3))) {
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

    game* g = gpGame;
    g->SetInfoFlag(FountainOfFortuneInfo, giCurPlayer);
    current_hero->luckBonus += cell->fountain_of_fortune_info.luck_bonus;
}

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
    game* g = gpGame;
    g->SetInfoFlag(FountainOfYouthInfo, giCurPlayer);
    current_hero->flags |= hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH;
    current_hero->moraleBonus++;
    current_hero->maxMobility += 400;
    current_hero->currMobility += 400;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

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

inline void advManager::DoEventBorderGuard(type_point point, NewmapCell* cell,
                                           bool human_player)
{
    unsigned char visitedFlags =
        gpGame->GuardFlags[cell->objectIndex];
    if (visitedFlags & giCurPlayerBit) {
        if (human_player) {
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_BORDER_GUARD_PROMPT),
                NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        }
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    } else if (human_player) {
        NormalDialog(AdventureEventText->GetText(
                         ADV_EVENT_TEXT_BORDER_GUARD_DENIED),
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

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

inline void advManager::DoEventBorderTent(NewmapCell* cell,
                                          bool human_player)
{
    if (gpGame->GuardFlags[cell->objectIndex]
        & giCurPlayerBit) {
        if (human_player)
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_BORDER_TENT_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_BORDER_TENT),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        gpGame->GuardFlags[cell->objectIndex] |= giCurPlayerBit;
    }
}

inline void advManager::DoEventBouy(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_BUOY) {
        if (human_player)
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_BUOY_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        current_hero->flags |= hero::HERO_FLAG_VISITED_BUOY;
        current_hero->moraleBonus += 1;
        gpGame->SetInfoFlag(BuoyInfo, giCurPlayer);
        if (human_player)
            NormalDialog(AdventureEventText->GetText(
                             ADV_EVENT_TEXT_BUOY),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_MORALE, 0, -1, 0, -1, 0, -1, 0);
    }
}

inline void advManager::DoEventCloverField(hero* current_hero,
                                           NewmapCell* cell,
                                           bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD) {
        if (human_player)
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_CLOVER_FIELD_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        current_hero->flags |= hero::HERO_FLAG_VISITED_CLOVER_FIELD;
        gpGame->SetInfoFlag(CloverFieldInfo, giCurPlayer);
        current_hero->luckBonus += 2;
        current_hero->currMobility = 0;
        if (human_player)
            NormalDialog(AdventureEventText->GetText(
                             ADV_EVENT_TEXT_CLOVER_FIELD),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
    }
}

inline void advManager::DoEventFaerieRing(hero* current_hero,
                                          NewmapCell* cell,
                                          bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING) {
        if (human_player)
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_FAERIE_RING_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog(AdventureEventText->GetText(
                             ADV_EVENT_TEXT_FAERIE_RING),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_FAERIE_RING;
        gpGame->SetInfoFlag(FaerieRingInfo, giCurPlayer);
        current_hero->luckBonus += 1;
    }
}

inline bool spell_level_order::operator()(SpellID first,
                                          SpellID second) const
{
    if (akSpellTraits[first].m_level == akSpellTraits[second].m_level)
        return strcmp(akSpellTraits[first].m_name,
                      akSpellTraits[second].m_name) < 0;
    return akSpellTraits[first].m_level > akSpellTraits[second].m_level;
}

// do_event_hero's only philai callee, taking the same pair in the same
// registers, and it is the AI's alternative to the human's HeroSwap on
// the very same branch. Declared file locally, the
// AI_approximate_strength precedent.
static void exchange_spells(hero* first_hero, hero* second_hero);
void AI_friendly_hero_meeting(hero* current_hero, hero* otherHero);

// The town test passes the point's three coordinates separately to
// GetTownId.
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

    if (gpGame->GetTownId(point.x, point.y, point.z) >= 0) {
        TownEvent(cell, point, human_player);
        return;
    }

    DoCombat(point, current_hero, &current_hero->heroArmy, target_hero->playerOwner, NULL,
             target_hero, &target_hero->heroArmy, -1, true, false);
}

// Allied heroes exchange every spell the other can learn through Scholar.
static void exchange_spells(hero* first_hero, hero* second_hero)
{
    const int magic_scholar_level = cppMax(
        first_hero->get_secondary_skill(eSecSkillMagicScholar),
        second_hero->get_secondary_skill(eSecSkillMagicScholar));
    std::vector<SpellID> spells_learned;
    std::vector<SpellID> spells_taught;
    SpellID spell;

    if (first_hero->get_secondary_skill(eSecSkillMagicScholar)
        < second_hero->get_secondary_skill(eSecSkillMagicScholar))
        std::swap(first_hero, second_hero);

    if (magic_scholar_level > 0
        && first_hero->IsWieldingArtifact(eArtifactSpellbook)
        && second_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        const int firstSpellLevel = min(
            magic_scholar_level + 1,
            first_hero->get_secondary_skill(eSecSkillWisdom) + 2);
        const int secondSpellLevel = min(
            magic_scholar_level + 1,
            second_hero->get_secondary_skill(eSecSkillWisdom) + 2);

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
                           + first_hero->get_secondary_skill(eSecSkillMagicScholar) + 2;
    spells_exchanged.push_back(spell_info);

    std::sort(spells_learned.begin(), spells_learned.end(),
              spell_level_order());
    std::sort(spells_taught.begin(), spells_taught.end(),
              spell_level_order());

    const int learnedIconCount = max(
        4, 7 - static_cast<int>(spells_taught.size()));
    const int taughtIconCount = max(
        3, 7 - static_cast<int>(spells_learned.size()));

    if (spells_learned.size() > 0) {
        msg += (*GameText)[GENERAL_TEXT_LEARNS_FRAGMENT];
        for (int i = 0; i < spells_learned.size(); i++) {
            if (i < learnedIconCount) {
                spell_info.resource = RES_SPELL;
                spell_info.qualifier = spells_learned[i];
                spells_exchanged.push_back(spell_info);
            }
            if (i > 0) {
                if (i == spells_learned.size() - 1)
                    msg += (*GameText)[GENERAL_TEXT_LIST_AND];
                else
                    msg += ", ";
            }
            msg += akSpellTraits[spells_learned[i]].m_name;
        }
        msg += format_string((*GameText)[GENERAL_TEXT_FROM_HERO_FORMAT], second_hero->name);
    }

    if (spells_taught.size() > 0) {
        if (spells_learned.size() > 0) {
            msg += ",";
            msg += (*GameText)[GENERAL_TEXT_LIST_AND];
        }
        msg += (*GameText)[GENERAL_TEXT_TEACHES_FRAGMENT];
        for (int i = 0; i < spells_taught.size(); i++) {
            if (i < taughtIconCount) {
                spell_info.resource = RES_SPELL;
                spell_info.qualifier = spells_taught[i];
                spells_exchanged.push_back(spell_info);
            }
            if (i > 0) {
                if (i == spells_taught.size() - 1)
                    msg += (*GameText)[GENERAL_TEXT_LIST_AND];
                else
                    msg += ", ";
            }
            msg += akSpellTraits[spells_taught[i]].m_name;
        }
        msg += format_string((*GameText)[GENERAL_TEXT_TO_HERO_FORMAT], second_hero->name);
    }

    msg += ".";
    extended_dialog(msg.c_str(), spells_exchanged, -1, -1, 0);
}

void advManager::DoEventLeanTo(hero* current_hero, ExtraInfoUnion* cell,
                               bool human_player)
{
    short itemId = cell->GetItemId();
    short amount = cell->GetLeanToAmount();

    if (amount == 0) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_LEAN_TO_EMPTY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        gpCurPlayer->LeanToFlags |= 1 << itemId;
    } else {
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
        + current_hero->get_secondary_skill(eSecSkillDiplomacy) * 2 >= 10) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_LIBRARY],
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
        current_hero->AdjustPrimarySkill(ePriSkillAttack, 2);
        current_hero->AdjustPrimarySkill(ePriSkillDefense, 2);
        current_hero->AdjustPrimarySkill(ePriSkillKnowledge, 2);
        current_hero->AdjustPrimarySkill(ePriSkillPower, 2);
        game* g = gpGame;
        g->SetInfoFlag(LibraryInfo, giCurPlayer);
        current_hero->LibraryFlags |= visit;
        return;
    }
    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_LIBRARY_UNWORTHY],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
}

TPrimarySkill AI_ChooseMagicSkill(hero* current_hero);

// `game* g = gpGame;` is spelled out, as in the war school.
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

    game* g = gpGame;
    g->SetInfoFlag(MagicSchoolInfo, giCurPlayer);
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

void advManager::DoEventMagicSpring(hero* current_hero, ExtraInfoUnion* cell,
                                    bool human_player)
{
    game* g = gpGame;
    g->SetInfoFlag(MagicSpringInfo, giCurPlayer);
    short itemId = cell->GetItemId();
    gpCurPlayer->MagicSpringFlags |= 1 << itemId;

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

void advManager::DoEventMagicWell(hero* current_hero, ExtraInfoUnion* cell,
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
        current_hero->mana = cap;
        current_hero->flags |= hero::HERO_FLAG_VISITED_MAGIC_WELL;
    }
    game* g = gpGame;
    g->SetInfoFlag(MagicWellInfo, giCurPlayer);
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
    UpdBottomView(true, true, true);
}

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

void do_monster_join_dialog(hero* inHero, armyGroup* monsters, int flag);

void advManager::DoEventMine(NewmapCell* cell, hero* current_hero,
                             type_point point, bool human)
{
    mine* current_mine = gpGame->GetMine(cell->extraInfo);
    if (gpGame->OnSameTeam(current_mine->playerOwner, giCurPlayer)) {
        if (current_mine->playerOwner == giCurPlayer && human)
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
            if (CombatMonsterEvent(
                    current_hero, current_mine->m_guards.armies[0],
                    &guard_count, cell, point,
                    eCreatureNone, 0, 0,
                    eCreatureNone, 0, 0)) {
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

    if (human)
        NormalDialog(gMineEventText[current_mine->type],
                     NORMAL_DIALOG_DEFAULT, -1, -1, current_mine->type,
                     -gMineCharacteristics[current_mine->type], -1, 0, -1, 0,
                     -1, 0);
    gpGame->ClaimMine(cell->extraInfo, giCurPlayer, const_normal_action);
}

void advManager::DoEventMysticalGarden(hero* current_hero, ExtraInfoUnion* cell,
                                       bool human_player)
{
    short itemId = cell->GetItemId();
    EGameResource resource = cell->GetGardenResource();
    gpCurPlayer->MysticalGardenFlags |= 1 << itemId;

    if (!cell->GardenIsFull()) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_MYSTICAL_GARDEN_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    short amount = resource == GOLD ? 500 : 5;
    if (human_player)
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MYSTICAL_GARDEN],
                     NORMAL_DIALOG_DEFAULT, -1, -1, resource, amount, -1, 0,
                     -1, 0, -1, 0);
    current_hero->GiveResource(resource, amount);
    cell->SetGardenEmpty();
}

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
    game* g = gpGame;
    g->SetInfoFlag(OasisInfo, giCurPlayer);
    current_hero->moraleBonus++;
    current_hero->maxMobility += 800;
    current_hero->currMobility += 800;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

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
    cell->is_trigger = 0;
    cell->type = NOTHING;
    prisoner->obscure_cell();

    FizzleCenter(FIZZLE_SOUND_PICKUP);
    animCtrPaused = OldAnimCtrPaused;
    ColorCyclingEnabled = OldColorCycling;

    CMCRecruitHero change(heroID, point, giCurPlayer);
    SendMapChange(&change);
    advWindow->UpdateHeroLocators(-1, true, true);
}

// The spell is written back BEFORE the hero is asked whether he can carry
// it: set_pyramid clears the guarded bit and re-stamps the same spell in
// one masked read-modify-write, and every later arm reads the local copy.
void advManager::do_event_pyramid(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, -1);
        UpdBottomView(false, true, true);
        NormalDialog(AdventureEventText->GetText(
                         ADV_EVENT_TEXT_PYRAMID_PROMPT),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (!cell->pyramid_is_guarded()) {
        if (human_player)
            NormalDialog(AdventureEventText->GetText(
                             ADV_EVENT_TEXT_PYRAMID_ROBBED),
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

    SpellID spell = cell->get_pyramid_spell();
    char cText[500];
    sprintf(cText, "%s'%s'.",
            AdventureEventText->GetText(ADV_EVENT_TEXT_PYRAMID_SPELL_PREFIX),
            akSpellTraits[spell].m_name);
    cell->set_pyramid(false, SpellID(spell));

    if (!current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        if (human_player) {
            strcat(cText, AdventureEventText->GetText(
                              ADV_EVENT_TEXT_PYRAMID_NO_SPELLBOOK_SUFFIX));
            NormalDialog(cText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0,
                         -1, 0, -1, 0);
        }
    } else if (akSpellTraits[spell].m_level
               > current_hero->get_secondary_skill(eSecSkillWisdom) + 2) {
        if (human_player) {
            strcat(cText, AdventureEventText->GetText(
                              ADV_EVENT_TEXT_PYRAMID_NO_WISDOM_SUFFIX));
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
    game* g = gpGame;
    g->SetInfoFlag(RallyFlagInfo, giCurPlayer);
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

void advManager::DoEventRefugeeCamp(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (!human_player) {
        if (cell->extraInfo == 0)
            return;
    } else {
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

        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &treasure->Guardians, -1, true, false))
            return;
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
void advManager::DoEventScholar(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    ExtraInfoUnion* info = static_cast<ExtraInfoUnion*>(
        static_cast<void*>(&cell->extraInfo));
    ScholarAwards award = info->GetScholarAward();
    if (award == const_scholar_spell) {
        SpellID spell = info->GetScholarSpell();
        if (current_hero->is_in_spellbook(spell)
            || akSpellTraits[spell].m_level
                   > current_hero->get_secondary_skill(eSecSkillWisdom) + 2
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
        int skill = info->GetScholarSecondarySkill();
        if (!current_hero->GiveSS(skill, 1)) {
            award = const_scholar_primary_skill;
        } else {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                    NORMAL_DIALOG_DEFAULT, -1, -1, RES_SECONDARY_SKILL,
                    current_hero->get_secondary_skill(TSecondarySkill(skill)) + skill * 3 + 2,
                    -1, 0, -1, 0, -1, 0);
        }
    }

    if (award == const_scholar_primary_skill) {
        int primary = info->GetScholarPrimarySkill();
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         primary + RES_PRIMARY_SKILL_ATTACK, 1, -1, 0, -1, 0,
                         -1, 0);
        current_hero->AdjustPrimarySkill(primary, 1);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

void advManager::DoEventSeaChest(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    type_artifact artifact;
    int reward = cell->GetSeaChestReward();
    if (reward == const_sea_chest_artifact
        && current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        reward = const_sea_chest_gold;

    switch (reward) {
    case const_sea_chest_nothing:
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_EMPTY],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        break;
    case const_sea_chest_gold:
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_GOLD],
                         NORMAL_DIALOG_DEFAULT, -1, -1, GOLD, 1500, -1, 0,
                         -1, 0, -1, 0);
        current_hero->GiveResource(GOLD, 1500);
        break;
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
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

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
void advManager::DoEventSkeleton(hero* current_hero, ExtraInfoUnion* cell,
                                 bool human_player)
{
    if (cell->SkeletonHasTreasure()) {
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact(TArtifact(cell->GetSkeletonArtifact()));
            if (human_player) {
                sprintf(gText,
                        "%s %s",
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
                        "%s.",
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

void advManager::DoEventShrine(hero* current_hero, NewmapCell* cell,
                               const char* prompt, GlobalInfoFlags type,
                               bool human_player)
{
    SpellID spell = cell->GetShrineSpell();
    std::string result;

    if (human_player)
        result = format_string("%s'%s'.", prompt,
                               akSpellTraits[spell].m_name);

    game* g = gpGame;
    g->SetInfoFlag(type, giCurPlayer);
    cell->SetCellVisited(current_hero->playerOwner);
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

void advManager::DoCustomSpellScroll(hero* current_hero, NewmapCell* cell,
                                     type_point point, bool human_player)
{
    TreasureData* treasure = get_treasure_data(cell);
    SpellID spell = SpellID(cell->extraInfo & 0xff);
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

        if (DoCombat(point, current_hero, &current_hero->heroArmy, -1, NULL, NULL,
                     &treasure->Guardians, -1, true, false))
            return;
        current_hero->CheckLevel();
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_CUSTOM_GUARDED_REWARD_FORMAT],
                    akSpellTraits[spell].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_SPELL, spell, -1, 0, -1, 0, -1, 0);
        }
        current_hero->GiveArtifact(artifact, 1, true);
        if (!human_player)
            AI_equip_artifacts(current_hero);
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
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
    current_hero->GiveArtifact(scroll, 1, true);
    if (!human_player)
        AI_equip_artifacts(current_hero);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

void advManager::DoEventStables(hero* current_hero, NewmapCell* cell,
                                bool human_player)
{
    char granted = STABLES_NOTHING;

    if (!(current_hero->flags & hero::HERO_FLAG_VISITED_STABLES)) {
        current_hero->flags |= hero::HERO_FLAG_VISITED_STABLES;
        current_hero->maxMobility += stables_bonus;
        current_hero->currMobility += stables_bonus;
        if (human_player)
            advWindow->UpdateHeroLocators(-1, true, true);
        granted = STABLES_MOVEMENT;
    }
    // The reward dialogs below show the Champion as their picture.
    if (current_hero->CreatureTypeCount(eCreatureCavalier)) {
        current_hero->UpgradeCreatures(eCreatureCavalier, eCreatureChampion);
        granted |= STABLES_UPGRADE;
    }

    if (!human_player)
        return;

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

void advManager::DoEventTemple(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    if (!(current_hero->flags
          & (hero::HERO_FLAG_VISITED_TEMPLE | hero::HERO_FLAG_TEMPLE_SUNDAY))) {
        game* g = gpGame;
        g->SetInfoFlag(TempleInfo, giCurPlayer);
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
    } else if (human_player) {
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_TEMPLE_VISITED],
                     NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    }
}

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
    game* g = gpGame;
    g->SetInfoFlag(TrainingGroundsInfo, giCurPlayer);
    current_hero->CheckLevel();
}

// The AI arm of DoTreasureDialog reaches this philai helper before the
// declaration accompanying its later tree-of-knowledge callers.
bool AI_choose_resource_or_experience(const hero* current_hero,
                                      EGameResource resource,
                                      int cost, int value);

// The gold-or-experience offer shared by the
// treasure chest and the campfire-style pickups.
void advManager::DoTreasureDialog(hero* current_hero, int amount,
                                  bool human_player)
{
    bool takeGold;
    int experience = static_cast<int>(current_hero->GetExperienceBonusFactor()
                                      * (amount - 500));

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
void advManager::DoEventTreeOfKnowledge(hero* current_hero,
                                        ExtraInfoUnion* cell,
                                        bool human_player)
{
    unsigned long visited = 1 << cell->GetItemId();
    if (current_hero->TreeOfKnowledgeFlags & visited) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    game* g = gpGame;
    g->SetInfoFlag(TreeOfKnowledgeInfo, giCurPlayer);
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
    current_hero->TreeOfKnowledgeFlags |= visited;
    current_hero->CheckLevel();
}

void advManager::DoEventWagon(hero* current_hero, ExtraInfoUnion* cell,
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

TCreatureType UpgradedCreatureType(TCreatureType type);
TCreatureType downgradedCreatureType(TCreatureType type);
bool IsBaseCreature(TCreatureType monType);

void advManager::monsters_give_reward(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (!cell->IsCustomized())
        return;

    MonsterData* reward = &map->CustomMonsterList[cell->get_custom_index()];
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
            type_artifact artifact(reward->Artifact);
            current_hero->GiveArtifact(artifact, 1, true);
            if (!human_player)
                AI_equip_artifacts(current_hero);
        }
    }

    int resource = 0;
    const int* qty = reward->ResQty;
    int remaining = NUM_RESOURCES;
    do {
        if (*qty) {
            if (human_player)
                NormalDialog("", NORMAL_DIALOG_DEFAULT, -1, -1, resource,
                             *qty, -1, 0, -1, 0, -1, 0);
            current_hero->GiveResource(resource, *qty);
        }
        ++resource;
        ++qty;
        --remaining;
    } while (remaining);
}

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

void AI_join_decision(hero* current_hero, TCreatureType creature, short amount);
bool AI_bribe_monsters(const hero* current_hero, NewmapCell* cell,
                       TCreatureType type, short amount,
                       long gold_cost);
void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);

// The two monsters_fight calls are separate sites: the human arm forwards
// `human_player` and the AI arm the literal false.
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
        monsters_fight(current_hero, cell, point, false);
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
            if (want_to_fight)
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
            sprintf(text,
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_MANY_FORMAT],
                    numMons, GetArmyName(iMonType, 2), cost);
            strcat(gText, text);
        }
        NormalDialog(gText, NORMAL_DIALOG_YESNO, -1, -1, GOLD, cost, -1, 0,
                     -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            if (want_to_fight)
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
int advManager::get_like_modifier(hero* current_hero, TCreatureType creature)
{
    int kinCount = 0;
    int armyCount = 0;
    TCreatureType like;

    if (gpGame->getAlignment(creature) == -1) {
        like = eCreatureNone;
    } else {
        like = gpGame->upgradedCreatureType(creature);
        if (like == eCreatureNone)
            like = gpGame->downgradedCreatureType(creature);
    }

    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (current_hero->heroArmy.numTroops[i] > 0) {
            armyCount += current_hero->heroArmy.numTroops[i];
            TCreatureType type = current_hero->heroArmy.armies[i];
            if (type == creature || type == like)
                kinCount += current_hero->heroArmy.numTroops[i] * 2;
        }
    }

    if (kinCount == 0)
        return 0;
    return kinCount > armyCount ? 2 : 1;
}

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

long AI_approximate_strength(const hero* current_hero);

void advManager::DoWanderingMonsterResult(NewmapCell* cell,
                                          hero* current_hero, type_point point,
                                          bool human_player)
{
    TCreatureType iMonType;
    iMonType = TCreatureType(cell->objectIndex);
    int iNumTroops = cell->monster_info.qty;
    int disposition = cell->monster_info.disposition;

    if (cell->IsCustomized()) {
        MonsterData* customMonster =
            &map->CustomMonsterList[cell->get_custom_index()];
        if (human_player && customMonster->Message.size() > 0)
            NormalDialog(customMonster->Message.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0,
                         -1, 0);
    }

    float strengthRatio =
        static_cast<float>(AI_approximate_strength(current_hero))
        / static_cast<float>(akCreatureTypeTraits[iMonType].AI_value
                             * iNumTroops);
    short like_modifier = get_like_modifier(current_hero, iMonType);
    short diplomacy = current_hero->get_secondary_skill(eSecSkillDiplomacy);
    short forceModifier = get_force_modifier(strengthRatio);

    if (!gpGame->sSetup.difficulty && human_player) {
        int cappedDiplomacy = min(diplomacy + 1, 3);
        diplomacy = cappedDiplomacy;
    }

    if (disposition > like_modifier + forceModifier + diplomacy) {
        monsters_fight(current_hero, cell, point, human_player);
        return;
    }

    bool wantToFight =
        disposition == like_modifier + forceModifier + diplomacy;
    if (disposition <= like_modifier + diplomacy + 1) {
        if (monsters_join(current_hero, cell, point, wantToFight,
                          human_player)) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                    current_hero, point))
                CheckEndGame(0);
            return;
        }
    } else if (disposition <= like_modifier + diplomacy * 2 + 1) {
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
void advManager::DoEventWarSchool(hero* current_hero, ExtraInfoUnion* cell,
                                  bool human_player)
{
    if (current_hero->WarSchoolFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_VISITED],
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }

    game* g = gpGame;
    g->SetInfoFlag(WarSchoolInfo, giCurPlayer);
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
        if (AI_choose_resource_or_experience(current_hero, GOLD, 1000,
                              current_hero->GetExperienceIncrement()))
            return;
        if (current_hero->GetPrimarySkill(ePriSkillAttack)
            > current_hero->GetPrimarySkill(ePriSkillDefense))
            whichStat = 1;
    }

    current_hero->AdjustPrimarySkill(whichStat, 1);
    current_hero->WarSchoolFlags |= 1 << cell->extraInfo;
    gpCurPlayer->resources[GOLD] -= 1000;
}

// The two guards on the AI arm are what the prompt replaces: it declines
// tombs its own team has already opened and tombs it could not carry the
// artifact out of (a full 64-slot backpack). The human arm asks instead,
// and reads the answer back out of heroWindowManager::dialogReturn.
void advManager::do_event_warrior_tomb(hero* current_hero, ExtraInfoUnion* cell,
                                    bool human_player)
{
    if (human_player) {
        NormalDialog(
            (*AdventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_PROMPT],
            NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    } else {
        if (cell->PlayerKnowsCell(giCurPlayer))
            return;
        if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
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

void advManager::do_event_water_wheel(hero* current_hero, ExtraInfoUnion* cell,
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
    game* g = gpGame;
    g->SetInfoFlag(WateringHoleInfo, giCurPlayer);
    current_hero->flags |= hero::HERO_FLAG_VISITED_WATERING_HOLE;
    current_hero->moraleBonus++;
    current_hero->maxMobility += 400;
    current_hero->currMobility += 400;
    if (human_player)
        advWindow->UpdateHeroLocators(-1, true, true);
}

void advManager::do_event_windmill(hero* current_hero, ExtraInfoUnion* cell,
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

void advManager::do_event_witch_hut(hero* current_hero, ExtraInfoUnion* cell,
                                 bool human_player)
{
    // Guard clauses keep all four dialogs.
    int skill = cell->get_witch_skill();

    cell->SetCellVisited(current_hero->playerOwner);
    gpGame->SetInfoFlag(WitchHutInfo, giCurPlayer);
    if (skill == -1) {
        if (human_player)
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_WITCH_HUT_NO_SKILL),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        return;
    }
    if (current_hero->get_secondary_skill(TSecondarySkill(skill))) {
        if (human_player) {
            sprintf(gText,
                    AdventureEventText->GetText(
                        ADV_EVENT_TEXT_WITCH_HUT_KNOWN_FORMAT),
                    akSSkillTraits[skill].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        return;
    }
    if (current_hero->numSSs >= kNumSecSkillsPerHero) {
        if (human_player) {
            sprintf(gText,
                    AdventureEventText->GetText(
                        ADV_EVENT_TEXT_WITCH_HUT_FULL_FORMAT),
                    akSSkillTraits[skill].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                         -1, 0, -1, 0, -1, 0);
        }
        return;
    }
    if (human_player) {
        sprintf(gText,
                AdventureEventText->GetText(
                    ADV_EVENT_TEXT_WITCH_HUT_LEARN_FORMAT),
                akSSkillTraits[skill].m_name);
        // The picture extra is the icon slot: three mastery frames per
        // skill, the basic one being 3*skill + 3.
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT, -1, -1,
                     RES_SECONDARY_SKILL, skill * 3 + 3, -1, 0, -1, 0, -1, 0);
    }
    current_hero->GiveSS(skill, 1);
    return;
}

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
               "telptout.wav",
               false, true, false);
}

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

inline void advManager::DoEventLighthouse(NewmapCell* cell,
                                          bool human_player)
{
    if (!gpGame->OnSameTeam(gpGame->GetMine(cell->extraInfo)->playerOwner,
                            giCurPlayer)) {
        if (human_player)
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_LIGHTHOUSE),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        gpGame->ClaimMine(cell->extraInfo, giCurPlayer,
                          const_normal_action);
    }
}

inline void advManager::DoEventMermaid(hero* current_hero, NewmapCell* cell,
                                       bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_MERMAID) {
        if (human_player)
            NormalDialog(
                AdventureEventText->GetText(ADV_EVENT_TEXT_MERMAID_VISITED),
                NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
    } else {
        if (human_player)
            NormalDialog(AdventureEventText->GetText(
                             ADV_EVENT_TEXT_MERMAID),
                         NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_GOOD_LUCK, 0, -1, 0, -1, 0, -1, 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_MERMAID;
        gpGame->SetInfoFlag(MermaidInfo, giCurPlayer);
        current_hero->luckBonus += 1;
    }
}

inline void advManager::do_event_whirlpool(hero* current_hero,
                                         NewmapCell* cell,
                                         bool human_player)
{
    type_point exit_point;
    if (gpGame->get_random_whirlpool(cell->extraInfo, exit_point)) {
        StopCursor(true);
        gpAdvManager->TeleportTo(current_hero, exit_point, NULL, false, true, false);
    }
}

// The adventure map's object dispatcher. Fifty-six arms are a single call to a handler
// this file already carries. Case order IS layout order. The whirlpool arm names
// gpAdvManager as its receiver, and the obelisk arm makes the dossier's single direct
// update. Campfire braces only its closing call.
void advManager::DispatchEvent(hero* current_hero, NewmapCell* cell, type_point point, bool human_player)
{
    int event = cell->type;
    MobilizeCurrHero(1, false, false);

    switch (event) {
    case ALTAR_OF_SACRIFICE:
        if (human_player) {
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
        }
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
        if (!human_player)
            AI_visit_black_market(current_hero,
                                  &gpGame->BlackMarkets[cell->extraInfo]);
        else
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
        if (human_player) {
            if (gpGame->cartographerFlags[cell->objectIndex]
                & giCurPlayerBit) {
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_VISITED],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
            if (gpCurPlayer->resources[GOLD] < 1000) {
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_NO_GOLD],
                             1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
                break;
            }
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
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                break;
            gpCurPlayer->resources[GOLD] += -1000;
            gpGame->MakeTerrainVisible(
                giCurPlayer,
                gpGame->cartographerMask[cell->objectIndex]);
            gpGame->cartographerFlags[cell->objectIndex]
                |= giCurPlayerBit;
            CompleteDraw(false);
            UpdateScreen(0, 0);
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
        if (human_player)
            doFreelancersGuild(current_hero);
        break;
    case QUEST_GUARD:
        map->m_questGuardList[cell->extraInfo].doEvent(
            current_hero, human_player, cell, point);
        break;
    case EYE_OF_MAGI:
        if (human_player)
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
        if (!gpGame->OnSameTeam(thisGarrison->playerOwner,
                                giCurPlayer)) {
            if (thisGarrison->garrisonArmy.HasCreatures()) {
                if (DoCombat(point, current_hero, &current_hero->heroArmy,
                             thisGarrison->playerOwner, NULL, NULL,
                             &thisGarrison->garrisonArmy, -1, true, false))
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
            for (int x = 0; x < MAP_WIDTH; x++) {
                for (int y = 0; y < MAP_HEIGHT; y++) {
                    NewmapCell* eyeCell =
                        gpGame->worldMap.cell(x, y, zEye);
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
        if (human_player)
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
            TransmitRemoteData(&msg, 0x7f, false, true);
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
            TransmitRemoteData(&msg, 0x7f, false, true);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              giCurPlayer, 20, false);
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen(0, 0);
        }
        break;
    case OCEAN_BOTTLE: {
        if (!human_player)
            break;
        int signIndex = cell->extraInfo;
        if (signIndex == -1)
            break;
        if (gpGame->signPool[signIndex].hasText) {
            NormalDialog(gpGame->signPool[signIndex].signText.c_str(),
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            NormalDialog(cRandomSignText[point.x % 25],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        break;
    }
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
        if (human_player)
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
    case SEER:
        map->SeerHutList[cell->extraInfo].DoSeerEvent(current_hero,
                                                          human_player);
        break;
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
    case SIGN: {
        if (!human_player)
            break;
        int signIndex = cell->extraInfo;
        if (signIndex == -1)
            break;
        if (gpGame->signPool[signIndex].hasText) {
            NormalDialog(gpGame->signPool[signIndex].signText.c_str(),
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        } else {
            NormalDialog(cRandomSignText[point.x % 25],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        break;
    }
    case SIREN:
        DoEventSiren(current_hero, cell, human_player);
        break;
    case SPELL_SCROLL:
        DoEventSpellScroll(current_hero, cell, point, human_player);
        break;
    case STABLES:
        DoEventStables(current_hero, cell, human_player);
        break;
    case TAVERN: {
        if (!human_player)
            break;
        type_point heroPos = current_hero->get_location();
        if (heroPos != point) {
            gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
            gpMouseManager->ShowPointer(true);
            DoMapTavern(point);
            advWindow->UpdateHeroLocators(-1, true, true);
        }
        break;
    }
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
        if (guildWindow)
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
        if (human_player)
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
        const int noGateExit = 0xff;
        if (exit_point.x == noGateExit) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_SUBTERRANEAN_BLOCKED],
                         1, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            break;
        }
        NewmapCell* exitCell = gpGame->get_cell(exit_point);
        if (exitCell->type == HERO) {
            if (gbRemoteOn) {
                CSetVisibilityMsg msg(exit_point, giCurPlayer, 1);
                TransmitRemoteData(&msg, 0x7f, false, true);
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
        } else {
            gpMouseManager->SetPointer(0, mouseManager::ADVENTURE_SET);
            gpMouseManager->ShowPointer(true);
            {
                type_university_window university_window(
                    current_hero, cell->get_university(), false);
                university_window.CenterWindow(-1, -1);
                university_window.DoModal(false);
            }
            gpGame->SetInfoFlag(UniversityInfo, giCurPlayer);
        }
        break;
    case WAGON:
        DoEventWagon(current_hero, cell, human_player);
        break;
    case WAR_MACHINE_FACTORY:
        if (!human_player) {
            AI_visit_war_factory(current_hero);
        } else {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_WAR_MACHINE_FACTORY_PROMPT],
                         2, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                break;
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
void advManager::EraseObj(NewmapCell* thisCell, type_point point,
                          bool record)
{
    int objectToErase = thisCell->object_type_index;
    if (objectToErase == -1)
        return;
    if (objectToErase < 0)
        return;
    if (objectToErase >= map->Objects.size())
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

    CMCEraseObject message(point);
    SendMapChange(&message);

    SetEnvironmentOrigin(get_map_center(), 1);
}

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

void advManager::TownEvent(NewmapCell* cell, type_point point,
                           bool human_player)
{
    town* thisTown = gpGame->GetTown(
        gpGame->GetTownId(point.x, point.y, point.z));
    hero* currentHero = gpGame->GetCurrHero();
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
    } else if (!thisTown->get_army().HasCreatures()
               && (thisTown->occupyingHero < 0
                   || thisTown->occupyingHero == currentHero->id)) {
        if (thisTown->garrisonHero > -1) {
            HeroLoses(gpGame->GetHero(thisTown->garrisonHero), -1);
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
    } else {
        hero* defender;
        armyGroup* enemy_army;

        if (thisTown->occupyingHero >= 0) {
            defender = gpGame->GetHero(thisTown->occupyingHero);
            if (thisTown->garrisonHero >= 0) {
                DoCombat(point, currentHero, &currentHero->heroArmy,
                         defender->playerOwner, NULL, defender, &defender->heroArmy,
                         -1, true, false);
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

        if (DoCombat(point, currentHero, &currentHero->heroArmy,
                     thisTown->playerOwner, thisTown, defender, enemy_army,
                     -1, true, false) == 0) {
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
    }

    thisTown->GiveSpells(NULL);
    currentHero->CheckLevel();
    gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures();
    gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources();
    CheckEndGame(0);
}

void advManager::EventSound(int eventID, int extraInfo)
{
    std::string sample_name;

    switch (eventID) {
    case MINE: {
        mine* currentMine = gpGame->GetMine(extraInfo);
        if (currentMine->m_guards.HasCreatures())
            sample_name = "mystery.wav";
        else
            sample_name = "flagmine.wav";
        break;
    }
    case FLOTSAM:
    case LEAN_TO:
    case WAGON:
    case WATER_WHEEL:
    case WINDMILL:
        sample_name = "Genie.wav";
        break;
    case SEPULCHER:
    case WARRIOR_TOMB:
        sample_name = "Graveyard.wav";
        break;
    case ALTAR_OF_SACRIFICE:
    case BLACK_BOX:
    case BLACK_MARKET:
    case DEAD_GUY:
    case OBELISK:
    case PYRAMID:
    case THIEVES_DEN:
        sample_name = "Mystery.wav";
        break;
    case CREATURE_BANK:
    case DERELICT_SHIP:
    case PRISON:
    case SHIPWRECK:
        sample_name = "Rogue.wav";
        break;
    case BORDER_GUARD:
    case BORDER_TENT:
    case UNDERGROUND_GATE:
    case BORDER_GATE:
    case QUEST_GUARD:
        sample_name = "Cavehead.wav";
        break;
    case CARTOGRAPHER:
    case COVER_OF_DARKNESS:
    case EYE_OF_MAGI:
    case HUT_OF_MAGI:
    case LIGHTHOUSE:
    case OBSERVATORY:
    case PILLAR_OF_FIRE:
        sample_name = "Lighthouse.wav";
        break;
    case SEA_CHEST:
    case TREASURE_CHEST:
        sample_name = "Chest.wav";
        break;
    case CAMPFIRE:
    case IDOL_OF_FORTUNE:
    case MYSTICAL_GARDEN:
        sample_name = "Expernce.wav";
        break;
    case CREATURE_GENERATOR_1:
    case CREATURE_GENERATOR_4:
    case GARRISON:
    case HILL_FORT:
    case REFUGEE_CAMP:
    case WAR_SCHOOL:
        sample_name = "Military.wav";
        break;
    case ARENA:
    case DEFENSE_TOWER:
    case MERC_CAMP:
        sample_name = "Nomad.wav";
        break;
    case ARTIFACT:
    case SHIPWRECK_SURVIVOR:
        sample_name = "Treasure.wav";
        break;
    case MAGIC_SCHOOL:
    case MAGIC_SPRING:
    case MAGIC_WELL:
        sample_name = "Faerie.wav";
        break;
    case LIBRARY:
    case POWER_SCHOOL:
    case SCHOLAR:
    case TRAINING_GROUNDS:
    case TREE_OF_KNOWLEDGE:
    case UNIVERSITY:
    case WITCH_HUT:
        sample_name = "Gazebo.wav";
        break;
    case BUOY:
    case FOUNTAIN_OF_YOUTH:
    case OASIS:
    case RALLY_FLAG:
    case WATERING_HOLE:
        sample_name = "Morale.wav";
        break;
    case CLOVER_FIELD:
    case FAERIE_RING:
    case FOUNTAIN_OF_FORTUNE:
    case MERMAID:
        sample_name = "Luck.wav";
        break;
    case GARDEN_OF_REVELATION:
    case SANCTUARY:
        sample_name = "GetProtection.wav";
        break;
    case SHRINE1:
    case SHRINE2:
    case SHRINE3:
    case TEMPLE:
        sample_name = "Temple.wav";
        break;
    case OCEAN_BOTTLE:
    case SHIPYARD:
    case SIGN:
    case STABLES:
    case TAVERN:
    case TRADING_POST:
    case WAR_MACHINE_FACTORY:
        sample_name = "Store.wav";
        break;
    case DRAGON_CITY:
        sample_name = "Dragon.wav";
        break;
    case SEER:
        sample_name = "Quest.wav";
        break;
    case SIREN:
    case WHIRLPOOL:
        sample_name = "Danger.wav";
        break;
    }

    if (sample_name.size())
        launch_sample(sample_name.c_str(), -1, 3);
}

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

void advManager::GeneratorEvent(hero* who, NewmapCell* eventCell, type_point point)
{
    int id = gpGame->GetGeneratorId(point.x, point.y, point.z);
    generator& currentGenerator = gpGame->generatorPool[id];

    if (currentGenerator.get_owner() == giCurPlayer) {
        bool canRecruit = false;
        std::string result;

        for (int i = 0; i < 4; i++) {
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
            } else if (!who->heroArmy.Add(creature,
                                      currentGenerator.population[i], -1)) {
                result += format_string((*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                    GetArmyName(creature, currentGenerator.population[i]));
            } else {
                currentGenerator.population[i] = 0;
            }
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

void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);

int advManager::CreatureBankEvent(hero* who, NewmapCell* cell, char* cText, type_point point, bool human_player)
{
    type_creature_bank& bank = cell->get_creature_bank();
    TCreatureType leader_monster = eCreatureNone;
    long creature_count = bank.guards.get_creature_total();
    if (human_player) {
        int best = 0;
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
            if (bank.guards.armies[i] != eCreatureNone
                && akCreatureTypeTraits[bank.guards.armies[i]].AI_value > best) {
                best = akCreatureTypeTraits[bank.guards.armies[i]].AI_value;
                leader_monster = bank.guards.armies[i];
            }
        }
    }

    DemobilizeCurrHero(false, true);
    int seed = point.y * 0x36814 + point.z * 0x3d0b5 + point.x * 0x29875
               + 0x14075;
    SRand(seed);
    int winner = DoCombat(point, who, &who->heroArmy, -1, NULL, NULL, &bank.guards,
                          seed, true, true);
    MobilizeCurrHero(0, false, true);
    if (winner)
        return 0;

    if (human_player) {
        std::vector<type_dialog_resource> resources;
        std::vector<std::string> reward_strings;
        std::string result;
        type_dialog_resource resource;

        if (bank.reward_creatures > 0) {
            resource.resource = RES_MONSTER;
            resource.qualifier = bank.reward_creature;
            resources.push_back(resource);
            result = format_string(
                "%d %s",
                bank.reward_creatures,
                GetArmyName(bank.reward_creature, bank.reward_creatures));
            reward_strings.push_back(result);
        }

        unsigned int i;
        for (i = 0; i < bank.artifacts.size(); i++) {
            resource.resource = RES_ARTIFACT;
            resource.qualifier = bank.artifacts[i];
            resources.push_back(resource);
            result = format_string(
                (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_NAME_WITH_ARTICLE_FORMAT],
                akArtifactTraits[bank.artifacts[i]].m_name);
            reward_strings.push_back(result);
        }

        for (int j = 0; j <= GOLD; j++) {
            if (bank.resources[j] > 0) {
                resource.resource = j;
                resource.qualifier = bank.resources[j];
                if (j == GOLD && bank.artifacts.size() > 0)
                    resource.resource = RES_SMALL_GOLD;
                resources.push_back(resource);
                result = format_string(
                    "%d %s",
                    resource.qualifier, gResourceNames[j]);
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

        // The initializer form yields seven states.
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

    unsigned int k;
    for (k = 0; k < bank.artifacts.size(); k++) {
        type_artifact artifact(bank.artifacts[k]);
        who->GiveArtifact(artifact, 1, true);
    }

    for (int m = 0; m <= GOLD; m++)
        who->GiveResource(m, bank.resources[m]);

    cell->creature_bank_info.empty = 1;
    who->CheckLevel();
    return 1;
}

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
    if (cell->extraInfo & 0x2000000) {
        if (human_player)
            NormalDialog(empty_text, NORMAL_DIALOG_DEFAULT, -1, -1,
                         RES_BAD_MORALE, 0, -1, 0, -1, 0, -1, 0);
        if (current_hero->flags & visited_flag)
            return;
        current_hero->flags |= visited_flag;
        current_hero->moraleBonus--;
        return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

int advManager::CombatMonsterEvent(hero* who, TCreatureType monType, int* numMons,
                                   NewmapCell* eventCell, type_point point,
                                   TCreatureType monType2, int numMons2,
                                   int numGroups2, TCreatureType monType3,
                                   int numMons3, int numGroups3)
{
    static double threshold[6] = { 3.0, 2.0, 1.5, 1.0, 0.67, 0.5 };
    static const int reorder_map[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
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

    DemobilizeCurrHero(false, true);

    const int event_seed = point.x * 0x3c907 + point.z * 0x4bb5f
                     + point.y * 0x4386d + 0x25ea7;
    SRand(event_seed);

    int combatValue = akCreatureTypeTraits[monType].AI_value * *numMons;
    if (monType2 != eCreatureNone)
        combatValue += akCreatureTypeTraits[monType2].AI_value * numMons2;
    if (monType3 != eCreatureNone)
        combatValue += akCreatureTypeTraits[monType3].AI_value * numMons3;

    double ratio = who->heroArmy.get_AI_value()
        * (who->get_primary_skill_total() + 40) / 40;
    ratio = quotient(static_cast<double>(who->heroArmy.get_AI_value()),
                     static_cast<double>(combatValue));

    int numGroups = 7;
    for (int thresholdIndex = 5;
         thresholdIndex > 0 && ratio >= threshold[thresholdIndex];
         --thresholdIndex)
        --numGroups;

    int chance = Random(1, 100);
    if (chance <= 20)
        --numGroups;
    if (chance >= 80 && numGroups < armyGroup::ARMY_GROUP_SLOT_COUNT)
        ++numGroups;

    if (monType2 != eCreatureNone)
        numGroups -= numGroups2;
    if (monType3 != eCreatureNone)
        numGroups -= numGroups3;
    if (numGroups < 1)
        numGroups = 1;
    if (numGroups > *numMons)
        numGroups = *numMons;

    armyGroup army_group;
    for (int i = 0; i < numGroups; ++i) {
        army_group.armies[i] = monType;
        army_group.numTroops[i] = *numMons / numGroups
                                  + (*numMons % numGroups > i);
    }

    if (gpGame->isBaseCreature(monType)
        && numGroups > 1
        && monType2 == eCreatureNone
        && monType3 == eCreatureNone
        && SRandom(1, 100) <= 50) {
        TCreatureType upgraded = gpGame->upgradedCreatureType(monType);
        army_group.armies[numGroups / 2] = upgraded;
    }

    int totalGroups = numGroups;
    if (monType2 != eCreatureNone) {
        for (int i = 0; i < numGroups2; ++i) {
            army_group.armies[numGroups + i] = monType2;
            army_group.numTroops[numGroups + i] =
                numMons2 / numGroups2 + (numMons2 % numGroups2 > i);
        }
        totalGroups += numGroups2;
    }

    if (monType3 != eCreatureNone) {
        for (int i = 0; i < numGroups3; ++i) {
            army_group.armies[totalGroups + i] = monType3;
            army_group.numTroops[totalGroups + i] =
                numMons3 / numGroups3 + (numMons3 % numGroups3 > i);
        }
    }

    if (monType2 != eCreatureNone || monType3 != eCreatureNone) {
        int tempNumTroops[armyGroup::ARMY_GROUP_SLOT_COUNT];
        TCreatureType tempArmies[armyGroup::ARMY_GROUP_SLOT_COUNT];
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            tempArmies[slot] = army_group.armies[slot];
            tempNumTroops[slot] = army_group.numTroops[slot];
        }
        for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            army_group.armies[i] =
                tempArmies[reorder_map[numGroups][numGroups3][i]];
            army_group.numTroops[i] =
                tempNumTroops[reorder_map[numGroups][numGroups3][i]];
        }
    }

    int result = DoCombat(point, who, &who->heroArmy, -1, NULL, NULL,
                          &army_group, event_seed, true, false);
    *numMons = army_group.get_creature_total(monType);
    MobilizeCurrHero(0, false, true);
    return result;
}

// The owner byte is read into a local before Deallocate runs and only spent
// afterwards, because the hero record does not survive the call.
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

void advManager::DoWhirlpool(hero* who)
{
    if (!gpGame->IsHuman(who->playerOwner))
        return;
    if (who->IsWieldingArtifact(eArtifactSeaCaptainsHat))
        return;

    int weakestValue = 99999999;
    int weakestArmy = -1;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (who->heroArmy.numTroops[i] > 0) {
            int value = who->heroArmy.numTroops[i]
                * akCreatureTypeTraits[who->heroArmy.armies[i]].baseFightValue;
            if (value < weakestValue) {
                weakestArmy = i;
                weakestValue = value;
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

void advManager::FizzleCenter(int whichSound)
{
    if (!bShowIt)
        return;
    switch (whichSound) {
    case FIZZLE_SOUND_KILL_FADE:
        strcpy(gText, "killfade.82M");
        break;
    case FIZZLE_SOUND_PICKUP:
        sprintf(gText,
                "pickup%02d.82M",
                Random(1, 7));
        break;
    default:
        return;
    }
    launch_sample(gText, -1, 3);
    gpMouseManager->HidePointer();
    gpWindowManager->SaveFizzleSourceX(0xc0, 0xa0, 0xe0, 0xe0);
    CompleteDraw(false);
    gpWindowManager->FizzleForwardX(0xc0, 0xa0, 0xe0, 0xe0, 0x41);
    gpMouseManager->ShowPointer(false);
}

void advManager::DoAIEvent(NewmapCell* cell, hero* current_hero, type_point point)
{
    if (point.x == current_hero->targetX
        && point.y == current_hero->targetY
        && point.z == current_hero->targetZ)
        current_hero->targetX = current_hero->targetY = -1;

    current_hero->currMobility = max(--current_hero->currMobility, 0);
    DispatchEvent(current_hero, cell, point, false);

    if (current_hero->playerOwner != -1)
        current_hero->CheckLevel();
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(0);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(0);
}

int advManager::DoNetCombat(CNetMsg* netMsg)
{
    hero* leftHero = NULL;
    armyGroup* leftArmyGroup = NULL;
    town* rightTown = NULL;
    hero* rightHero = NULL;
    armyGroup* rightArmyGroup = NULL;
    int right_player = -1;

    CCombatInitMsg combatInitMsg;
    combatInitMsg.readMessage(netMsg);

    if (IsIconic(hwndApp))
        ShowWindow(hwndApp, SW_RESTORE);
    SetForegroundWindow(hwndApp);

    int iFromWho;
    type_point point;
    int iSeed;
    signed char iWinner;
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

// Their scalar prefix is written by SendHeroTownData and read back by
// ReceiveHeroTownData; the tail hands the five sub-objects to the
// serializers they own - armyGroup's, town's and hero's - with the
// CURRENT save version baked in, because a net packet is never a
// back-level file.
const int g_netCombatSaveVersion = 42;

bool CCombatInitMsg::read(TAbstractFile* infile)
{
    infile->read(&m_point, sizeof(m_point));
    m_leftHero = readValue<char>(infile) != 0;
    m_rightTown = readValue<char>(infile) != 0;
    m_rightHero = readValue<char>(infile) != 0;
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

// The mirror. `write` is const across this whole message family - it is
// the base class's virtual - while every sub-object's own save() is not,
// so the five member calls share one mutable alias.
bool CCombatInitMsg::write(TAbstractFile* outfile) const
{
    CCombatInitMsg* record = const_cast<CCombatInitMsg*>(this);

    outfile->write(&m_point, sizeof(m_point));
    writeValue<char>(outfile, m_leftHero);
    writeValue<char>(outfile, m_rightTown);
    writeValue<char>(outfile, m_rightHero);
    writeValue<int>(outfile, m_seed);
    writeValue<char>(outfile, m_winner);
    writeValue<char>(outfile, m_retreatWin);
    writeValue<char>(outfile, m_combatSurrender);
    writeValue<char>(outfile, m_leftOwner);
    writeValue<int>(outfile, m_leftGold);
    writeValue<char>(outfile, m_rightOwner);
    writeValue<int>(outfile, m_rightGold);

    record->m_leftArmyGroup.save(outfile);
    record->m_rightArmyGroup.save(outfile);
    record->m_town.save(outfile);
    record->m_leftHeroData.save(outfile);
    record->m_rightHeroData.save(outfile);
    return true;
}

// The RAII pause DoCombat holds across a whole battle; the class shape
// lives in events.h.
inline CTurnDurationPause::CTurnDurationPause()
{
    g_turnDuration.Pause();
    if (gbGoSolo) {
        gpGame->player[giSoloPos].isLocal = true;
        gpGame->player[giSoloPos].isHuman = true;
    }
}

// This is a written destructor.
inline CTurnDurationPause::~CTurnDurationPause()
{
    g_turnDuration.Resume();
    if (gbGoSolo && giCurPlayer == giSoloPos) {
        gpGame->player[giSoloPos].isLocal = false;
        gpGame->player[giSoloPos].isHuman = false;
    }
}

// cText/alternate_layout ride to SetupCombat; bFinishHeroes gates the level-pick
// wait. All callees are already declared (cmbtmgr.h, remotedlg.h, exec.h,
// game.h). Spell-array consolidation: removing army's duplicate spellInfluence
// overlay makes its copy constructor exact. Disposable Gruntz forest search
// (seed 20260906, baseline + 16 variants per placement).
int advManager::DoCombat(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long iRightPlayer, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int iSeed, bool bFinishHeroes, bool alternate_layout)
{
    int iLeftPlayer = leftHero ? leftHero->playerOwner : -1;
    hero* loser;
    int winning_player;
    CTurnDurationPause turnDurationPause;

    bool rightHuman =
        iRightPlayer >= 0 && gpGame->IsHuman(iRightPlayer);
    bool leftHuman = iLeftPlayer >= 0 && gpGame->IsHuman(iLeftPlayer);
    if (iSeed == -1)
        iSeed = Random(1, 1000);
    DemobilizeCurrHero(false, true);
    Reseed(0, 0);

    bool replay = false;
    if (gbGoSolo && gbGoSoloTest)
        replay = true;
    if (!rightHuman && !leftHuman && !replay) {
        hero* loser;
        int winning_player;
        int iWinner;
        NewmapCell* target = gpGame->get_cell(point);
        if (AI_quick_combat(leftHero, rightHero, *rightArmyGroup, rightTown,
                            target))
            iWinner = 0;
        else
            iWinner = 1;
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
        return iWinner;
    }

    gpMouseManager->SetPointer(2, mouseManager::DEFAULT_SET);
    gpMouseManager->ShowPointer(true);
    gbInCombat = 1;
    int iSavePlayer = giCurPlayer;
    int bSaveShowIt = bShowIt;

    if (iLeftPlayer >= 0 && iRightPlayer >= 0
        && gpGame->IsHuman(iRightPlayer)) {
        if (!gpGame->IsLocalHuman(iRightPlayer)) {
            iCombatControlNetPos[0] = gpGame->GetLocalPlayerGamePos();
            iCombatControlNetPos[1] = iRightPlayer;
            SendHeroTownData(point, leftHero, leftArmyGroup, iRightPlayer,
                             rightTown, rightHero, rightArmyGroup, iSeed,
                             iRightPlayer, 0, false, false);
            if (!gpGame->IsHuman(iLeftPlayer)) {
                CWaitForRemoteBattleDlg dlg;
                dlg.Wait(iRightPlayer);
                if (dlg.m_combatInitMsgReceived) {
                    int iFromWho;
                    hero* tleftHero;
                    armyGroup* tleftArmyGroup;
                    int temp_right_player;
                    town* trightTown;
                    hero* trightHero;
                    armyGroup* trightArmyGroup;
                    signed char winnerId;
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
            char sText[256];
            const char* target;
            if (rightTown)
                target = GameText->GetText(GENERAL_TEXT_ATTACK_TARGET_TOWN);
            else if (rightHero)
                target = GameText->GetText(GENERAL_TEXT_ATTACK_TARGET_HERO);
            else
                target = GameText->GetText(GENERAL_TEXT_ATTACK_TARGET_GARRISON);
            sprintf(sText, GameText->GetText(GENERAL_TEXT_TOWN_UNDER_ATTACK_FORMAT),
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
            && gpCombatManager->winner == 1) {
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
            sprintf(gText, GameText->GetText(GENERAL_TEXT_NECROMANCY_RAISE_ONE_FORMAT),
                    GetArmyName(gpCombatManager->skeleton_type, 1));
        } else {
            sprintf(gText, GameText->GetText(GENERAL_TEXT_NECROMANCY_RAISE_MANY_FORMAT),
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

void advManager::SendHeroTownData(type_point point, hero* leftHero, armyGroup* leftArmyGroup, long right_player, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, int iSeed, int toWhoNetPos, int iWinner, bool bRetreatWin, bool bCombatSurrender)
{
    CCombatInitMsg msg;
    msg.m_point = point;
    msg.m_leftHero = leftHero != NULL;
    msg.m_rightHero = rightHero != NULL;
    msg.m_rightTown = rightTown != NULL;
    msg.m_seed = iSeed;
    msg.m_winner = iWinner;
    msg.m_retreatWin = bRetreatWin;
    msg.m_combatSurrender = bCombatSurrender;

    if (leftHero) {
        msg.m_leftOwner = leftHero->playerOwner;
        msg.m_leftGold =
            gpGame->player[leftHero->playerOwner].resources[GOLD];
    } else {
        msg.m_leftOwner = -1;
        msg.m_leftGold = 0;
    }
    msg.m_rightOwner = right_player;
    if (rightHero)
        msg.m_rightGold =
            gpGame->player[rightHero->playerOwner].resources[GOLD];
    else
        msg.m_rightGold = 0;

    msg.m_leftArmyGroup = *leftArmyGroup;
    msg.m_rightArmyGroup = *rightArmyGroup;
    if (rightTown)
        msg.m_town = *rightTown;
    if (leftHero)
        msg.m_leftHeroData = *leftHero;
    if (rightHero)
        msg.m_rightHeroData = *rightHero;

    int result = msg.send(toWhoNetPos, false, true);
    if (!result)
        ShutDown(NULL);
}

void advManager::ReceiveHeroTownData(CCombatInitMsg* pCombatInitMsg, int* iFromWho, type_point& point, hero** leftHero, armyGroup** leftArmyGroup, int* right_player, town** rightTown, hero** rightHero, armyGroup** rightArmyGroup, int* iSeed, signed char* iWinner, bool* bRetreatWin, bool* bCombatSurrender)
{
    *leftHero = NULL;
    *leftArmyGroup = NULL;
    *rightTown = NULL;
    *rightHero = NULL;
    *rightArmyGroup = NULL;
    *right_player = -1;

    *iFromWho = pCombatInitMsg->m_netmsg.m_from;
    point = pCombatInitMsg->m_point;
    int bLeftHero = pCombatInitMsg->m_leftHero;
    int hasRightTown = pCombatInitMsg->m_rightTown;
    int hasRightHero = pCombatInitMsg->m_rightHero;
    *iSeed = pCombatInitMsg->m_seed;
    *iWinner = pCombatInitMsg->m_winner;
    *bRetreatWin = pCombatInitMsg->m_retreatWin;
    *bCombatSurrender = pCombatInitMsg->m_combatSurrender;

    if (pCombatInitMsg->m_leftOwner > 0)
        gpGame->player[pCombatInitMsg->m_leftOwner].resources[GOLD] =
            pCombatInitMsg->m_leftGold;
    int rightOwner = pCombatInitMsg->m_rightOwner;
    *right_player = rightOwner;
    if (rightOwner > 0)
        gpGame->player[rightOwner].resources[GOLD] =
            pCombatInitMsg->m_rightGold;

    *leftArmyGroup = new armyGroup;
    **leftArmyGroup = pCombatInitMsg->m_leftArmyGroup;
    *rightArmyGroup = new armyGroup;
    **rightArmyGroup = pCombatInitMsg->m_rightArmyGroup;

    if (hasRightTown) {
        town* newTown = new town;
        *rightTown = newTown;
        *newTown = pCombatInitMsg->m_town;
    }

    iCombatControlNetPos[0] = *iFromWho;
    iCombatControlNetPos[1] = gpGame->GetLocalPlayerGamePos();

    if (bLeftHero) {
        hero* newHero = new hero;
        *leftHero = newHero;
        *newHero = pCombatInitMsg->m_leftHeroData;
    }
    if (hasRightHero) {
        hero* newHero = new hero;
        *rightHero = newHero;
        *newHero = pCombatInitMsg->m_rightHeroData;
    }
}

// CWaitForRemoteBattleDlg has no user-declared destructor (the inherited
// CAnimatedDlg virtual destructor keeps it virtual).
