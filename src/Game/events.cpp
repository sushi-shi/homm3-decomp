#include "era.h"
#include "era_hooks.h"
#include "era_dwelling_types.h"
#include "era_language.h"
#include "era_before_battle.h"
#include "era_battle_keys.h"
#include "era_dwellings.h"
#include "era_beasts.h"
#include "era_career.h"
#include "era_mixed.h"
#include "era_options.h"
#include "era_battle_hooks.h"
#include "era_field.h"
#include "era_relics.h"
#include "era_training.h"
#include "era_sorcery.h"
#include "era_creature_bank.h"
#include "era_object_sounds.h"
#include "era_bank_rewards.h"
#include "era_machines.h"
#include "era_specialist.h"
#include "era_dialog.h"
#include "era_mithril.h"
#include "era_gear.h"
#include "era_actions.h"
#include "era_calendar.h"
#include "era_emissary.h"
#include "era_magic.h"
#include "era_maps.h"
#include "era_landmarks.h"
#include "era_skills.h"
#include "era_factions.h"
#include "era_sites.h"
#include "era_visits.h"
#include "era_fate.h"
#include "era_shop.h"
#include "era_repairs.h"
#include "era_rematch.h"
#include "terrain.h"
#include "includes.h"

#include <algorithm>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "mapcell.h"
#include "findpath.h"
#include "difficulty.h"
#include "game.h"
#include "hdoptions.h"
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
#include "mirroredmap.h"
#include "misc.h"
#include "mousemgr.h"
#include "netgame.h"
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
#include "townmgr_globals.h"
#include "tradpost.h"
#include "university_window.h"
#include "winmgr.h"
#include "packed_words.h"
#include "Platform/File.h"
#include "Platform/Folder.h"

// The artifact and sign rows point into the corresponding text resources.
const TTextResource* AdventureEventText;
const TTextResource* RandomSignText;
const char* gArtifactEvent[kNumArtifactTypes];
const TTextResource* ArtifactEventText;
const i32 kNumRandomSigns = 25;
const char* cRandomSignText[kNumRandomSigns];

// The fallback is a fixed row for this column. Reopening or reloading
// the sign uses the same localized line without modifying the map.
const char* Era::signLine(const NewmapCell& cell,const type_point& p)
{
    const Sign& sign = gpGame->signPool[cell.extraInfo];
    return sign.hasText ? sign.signText.shown(MAP_TEXT_SIGN, p) : cRandomSignText[p.x % kNumRandomSigns];
}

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
    // Only WoG's file has rows for its artifacts.
    for (i32 i = 0; i < kNumArtifactTypes; i++)
        gArtifactEvent[i] = i < ArtifactEventText->GetNumberOfStrings() ? ArtifactEventText->GetText(i) : "";
    return true;
}

bool InitializeRandomSignText()
{
    RandomSignText = ResourceManager::GetText(
        "randsign.txt");
    if (!RandomSignText)
        return false;
    for (i32 i = 0; i < kNumRandomSigns; i++)
        cRandomSignText[i] = RandomSignText->GetText(i);
    return true;
}

// UN:L (ShowThis in common.cpp) leaves the view on the target. A
// script that wants to move back issues another UN:L, often with delay 0.
void advManager::showPlace(type_point place, i32 wait)
{
    DemobilizeCurrHero(false, true);
    map_origin.x = place.x - HERO_VIEW_TILE_X;
    map_origin.y = place.y - HERO_VIEW_TILE_Y;
    map_origin.z = place.z;
    CompleteDraw(false);
    UpdateRadar(true, true, false, false, false);
    UpdateScreen();
    GameTime::Delay(wait);
    CompleteDraw(false);
    UpdateScreen();
}

void advManager::EraseAndFizzle(NewmapCell* eventCell, type_point point,
                                i32 fizzleSound)
{
    bool OldCyclingValue = ColorCyclingEnabled;
    ColorCyclingEnabled = false;
    bool savedPause = animCtrPaused;
    animCtrPaused = true;

    CompleteDraw(false);
    UpdateScreen();
    EraseObj(eventCell, point, true);
    FizzleCenter(fizzleSound);

    animCtrPaused = savedPause;
    ColorCyclingEnabled = OldCyclingValue;
}

// The shipyard stores the berth coordinates. The boat stays on the same level.
void advManager::DoEventShipyard(NewmapCell* cell, type_point point, bool human_player)
{
    // Retail bug: if a town is selected, this selects the next hero, or the
    // next town when no hero is left.
    MobilizeCurrHero();

    if (!gpGame->OnSameTeam(cell->shipyard_info.owner, giCurPlayer))
        gpGame->ClaimShipyard(point, giCurPlayer);

    if (!human_player)
        return;

    type_point boat_point(
        cell->shipyard_info.boatX,
        cell->shipyard_info.boatY,
        static_cast<i16>(point.z));

    if (boat_point.x == ShipyardInfo::NO_BOAT) {
        if (!gpGame->GetCurrHero()) {
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ABANDONED_SHIPYARD],
                         NORMAL_DIALOG_DEFAULT);
        } else {
            NormalDialog(
                format_string(
                    (*GameText)[GENERAL_TEXT_SHIPYARD_BLOCKED_FORMAT],
                    gpGame->GetCurrHero()->get_name()).c_str(),
                NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    // Retail bug: the active hero was taken off its tile above. If its own
    // ship lies on the berth, the berth looks empty and a second ship is
    // built on the same tile.
    NewmapCell* boatCell = gpGame->get_cell(boat_point);

    // Retail bug: only a berth with a trigger tests the global boat limit.
    // On an empty berth the player can press Buy, and no boat appears.
    if (boatCell->is_trigger
        && (boatCell->type == BOAT || boatCell->type == HERO
            || gpGame->GetBoatsBuilt() >= Era::boatLimit())) {
        NormalDialog((*GameText)[GENERAL_TEXT_BOAT_BUILD_BLOCKED],
                     NORMAL_DIALOG_DEFAULT, 208, 40);
        return;
    }

    if (gpGame->player[giCurPlayer].resources[GOLD] < BOAT_GOLD_COST
        || gpGame->player[giCurPlayer].resources[WOOD] < BOAT_WOOD_COST) {
        NormalDialog((*GameText)[GENERAL_TEXT_BOAT_PURCHASE_CANNOT_AFFORD],
                     NORMAL_DIALOG_DEFAULT);
        return;
    }
    DoShipyard(eTownCastle);
    if (gpWindowManager->dialogReturn != DIALOG_RETURN_OK)
        return;
    if (gpGame->CreateBoat(cell->shipyard_info.boatX, cell->shipyard_info.boatY,
                           point.z, giCurPlayer, false, BOAT_TYPE_SHIPYARD) == -1)
        return;

    gpGame->player[giCurPlayer].resources[GOLD] -= BOAT_GOLD_COST;
    gpGame->player[giCurPlayer].resources[WOOD] -= BOAT_WOOD_COST;
}

void advManager::DoEventAnchor(hero* current_hero, bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_IN_BOAT) {
        current_hero->flags &= ~hero::HERO_FLAG_IN_BOAT;
        if (!(current_hero->flags & hero::HERO_FLAG_CHEAT_MOVEMENT)) {
            if (current_hero->IsWieldingArtifact(eArtifactAdmiralsHat)) {
                i32 oldMaxMovePoints = current_hero->maxMobility;
                i32 oldMovePoints = current_hero->currMobility;
                current_hero->maxMobility = current_hero->GetMobility(false);
                current_hero->currMobility =
                    oldMovePoints * current_hero->maxMobility / oldMaxMovePoints;
            } else {
                current_hero->currMobility = Era::boardingMovement(*current_hero);
            }
            advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
        }

        current_hero->facing = cursorDirection;
        cursorType = HERO;
        cursorBaseFrame = 0;
        cursorSequence = current_hero->GetStandSequence();
        cursorVisible = true;
        FizzleCenter(FIZZLE_SOUND_KILL_FADE);

        i32 bFoughtBattle;
        CheckAdjacentMon(&bFoughtBattle);
    }
}

void advManager::EventSound(NewmapCell* cell)
{
    const char* enter = Era::visitSound(cell);
    if (!enter)
        EventSound(cell->type, cell->extraInfo);
    else if (*enter)
        launch_sample(enter);
}

// Each hero can train once at each arena.
void advManager::DoEventArena(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->VisitedArena(cell)) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ARENA_VISITED],
                         NORMAL_DIALOG_DEFAULT);
        return;
    }

    TPrimarySkill skill = ePriSkillAttack;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ARENA],
                     NORMAL_DIALOG_CHOOSE_OPTIONAL, DIALOG_CENTER, DIALOG_CENTER,
                     RES_PRIMARY_SKILL_ATTACK, 2, RES_PRIMARY_SKILL_DEFENSE, 2);
        switch (gpWindowManager->dialogReturn) {
        case DIALOG_RETURN_CHOICE_1:
            skill = ePriSkillAttack;
            break;
        case DIALOG_RETURN_CHOICE_2:
            skill = ePriSkillDefense;
            break;
        default:
            // "game bug fixes extended.dll" (0x49E4ED): no answer, no training.
            if (Era::plugins())
                return;
        }
    } else if (current_hero->GetPrimarySkill(ePriSkillAttack)
               > current_hero->GetPrimarySkill(ePriSkillDefense)) {
        skill = ePriSkillDefense;
    }

    current_hero->AdjustPrimarySkill(skill, 2);
    current_hero->SetVisitedArena(cell);
}

void advManager::GiveArtifact(hero* current_hero, type_point point,
                              bool human_player, Era::AdventureVisit& visit, bool ordinaryText)
{
    NewmapCell* cell = GetCell(point);
    const bool standard = !Era::taking(*current_hero, point, human_player);
    if (!visit.refresh(current_hero, cell))
        return;

    type_artifact artifact;
    artifact.type = cell->GetArtifactIndex();
    if (standard && ordinaryText && human_player) {
        NormalDialog(gArtifactEvent[artifact.type], NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                     RES_ARTIFACT, artifact.type);
        if (!visit.refresh(current_hero, cell) || cell->GetArtifactIndex() != artifact.type)
            return;
    }
    if (standard && !Era::collectExtraMachine(current_hero,artifact.type))
        current_hero->GiveArtifact(artifact);
    if (!human_player)
        AI_equip_artifacts(current_hero);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    current_hero->CheckLevel();
}

void advManager::DoEventFreeArtifact(hero* current_hero,
                                     NewmapCell* cell,
                                     type_point point,
                                     bool human_player, Era::AdventureVisit& visit)
{
    // A skill-gated pickup keeps its native message. For an ordinary
    // pickup the chosen reward can supply the message instead.
    const bool plain = cell->GetArtifactPrice() == const_free_artifact;
    if (human_player && !plain) {
        i16 artifact = cell->GetArtifactIndex();
        // The panel names the artifact under its picture.
        const TObjectPanelMessage panel(TObjectPanelMessage::LAYOUT_ICONS, "",
                                        RES_ARTIFACT, artifact);
        ObjectMessage(gArtifactEvent[artifact], RES_ARTIFACT, artifact,
                      const_no_resource, 0, &panel);
    }
    GiveArtifact(current_hero, point, human_player, visit, plain);
}

void advManager::FightForArtifact(hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player, Era::AdventureVisit& visit)
{
    TCreatureType monster_type = cell->GetArtifactDefender();
    i32 amount = cell->artifact_info.guard_qty;
    i16 artifact = cell->GetArtifactIndex();

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        UpdBottomView(false, true, true);
        sprintf(gText, (*GameText)[GENERAL_TEXT_GUARDED_ARTIFACT_PROMPT_FORMAT],
                armyGroup::GetArmySizeName(amount, ARMY_SIZE_GUARD),
                GetArmyName(monster_type),
                GetArmyName(monster_type));
        NormalDialog(gText, NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_FIGHT_DECLINED],
                         NORMAL_DIALOG_DEFAULT);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    if (!visit.refresh(current_hero, cell) || cell->GetArtifactDefender() != monster_type ||
        i32(cell->artifact_info.guard_qty) != amount)
        return;
    if (!CombatMonsterEvent(current_hero, monster_type, &amount, cell, point,
                            eCreatureNone, 0, 0,
                            eCreatureNone, 0, 0)) {
        if (!visit.resume(current_hero, cell))
            return;
        current_hero->CheckLevel();
        if (human_player) {
            sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_GUARDED_REWARD_FORMAT],
                    akArtifactTraits[artifact].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_ARTIFACT, artifact);
        }
        GiveArtifact(current_hero, point, human_player, visit);
    }
}

void advManager::PayForArtifact(hero* current_hero, NewmapCell* cell,
                                type_point point, const char* dialog_text,
                                i16 gold_cost, i16 resource_cost,
                                bool human_player, Era::AdventureVisit& visit)
{
    const i32 price = cell->GetArtifactPrice();
    EGameResource resource_type = cell->GetArtifactResourceCost();

    if (human_player) {
        char resource_name[50];
        i16 artifact = cell->GetArtifactIndex();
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
        NormalDialog(gText, NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER,
                     RES_ARTIFACT, artifact);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_DECLINED],
                         NORMAL_DIALOG_DEFAULT);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    if (!visit.refresh(current_hero, cell) || cell->GetArtifactPrice() != price ||
        cell->GetArtifactResourceCost() != resource_type ||
        current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
        return;
    i32* resources = gpGame->player[current_hero->playerOwner].resources;
    if (resources[GOLD] >= gold_cost
        && resources[resource_type] >= resource_cost) {
        resources[GOLD] -= gold_cost;
        resources[resource_type] -= resource_cost;
        GiveArtifact(current_hero, point, human_player, visit);
    } else if (human_player) {
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_CANNOT_AFFORD],
                     NORMAL_DIALOG_DEFAULT);
    }
}

void advManager::DoArtifactSkillRequirement(
    hero* current_hero, NewmapCell* cell, type_point point,
    TSecondarySkill skill, const char* dialog_text, bool human_player, Era::AdventureVisit& visit)
{
    if (current_hero->SSLevel[skill]) {
        DoEventFreeArtifact(current_hero, cell, point, human_player, visit);
    } else if (human_player) {
        i16 artifact = cell->GetArtifactIndex();
        sprintf(gText, dialog_text, akArtifactTraits[artifact].m_name);
        NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
    }
}

TreasureData* advManager::get_treasure_data(NewmapCell* cell) const
{
    return &map->CustomTreasureList[cell->get_custom_index()];
}

static void showArtifactGuardians(const armyGroup& guardians)
{
    std::string first_guard_amount;
    std::string guards;
    std::string first_guard;
    std::string msg;
    armyGroup guard_list;
    guard_list.Initialize();
    i32 i;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
        if (guardians.armies[i] != eCreatureNone)
            guard_list.Add(guardians.armies[i],
                           guardians.numTroops[i]);
    }
    i32 num_armies = guard_list.GetNumArmies();
    first_guard_amount =
        armyGroup::GetArmySizeName(
            guard_list.numTroops[0], ARMY_SIZE_GUARD);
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
                guard_list.numTroops[i], ARMY_SIZE_GUARD);
            guards += " ";
            guards += GetArmyName(guard_list.armies[i]);
        }
    }
    msg = format_string((*GameText)[GENERAL_TEXT_GUARDED_ARTIFACT_PROMPT_FORMAT],
                        first_guard_amount.c_str(),
                        guards.c_str(), first_guard.c_str());
    NormalDialog(msg.c_str(), NORMAL_DIALOG_YESNO);
}

// A custom message takes the place of the guardian list in the prompt.
void advManager::DoCustomArtifact(hero* current_hero, NewmapCell* cell,
                                  type_point point, bool human_player, Era::AdventureVisit& visit)
{
    TreasureData* treasure = get_treasure_data(cell);
    i16 artifactId = cell->GetArtifactIndex();

    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        if (human_player) {
            if (!treasure->Message.empty()) {
                OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
                UpdBottomView(false, true, true);
                NormalDialog(treasure->Message.shown(MAP_TEXT_MESSAGE, point), NORMAL_DIALOG_YESNO);
            } else {
                showArtifactGuardians(treasure->Guardians);
            }
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (!visit.refresh(current_hero, cell) || !cell->IsCustomized())
            return;
        treasure = get_treasure_data(cell);
        if (!treasure || !treasure->HasCustomGuardians || !treasure->Guardians.GetNumArmies() ||
            DoCombat(point, current_hero, &current_hero->heroArmy,
                     NO_PLAYER, NULL, NULL, &treasure->Guardians))
            return;
        if (!visit.resume(current_hero, cell))
            return;
        current_hero->CheckLevel();
        if (human_player) {
            sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_GUARDED_REWARD_FORMAT],
                    akArtifactTraits[artifactId].m_name);
            const TObjectPanelMessage panel(TObjectPanelMessage::LAYOUT_ICONS,
                                            "", RES_ARTIFACT, artifactId);
            ObjectMessage(gText, RES_ARTIFACT, artifactId,
                          const_no_resource, 0, &panel);
        }
    } else if (human_player) {
        const char* message = !treasure->Message.empty()
            ? treasure->Message.shown(MAP_TEXT_MESSAGE, point) : gArtifactEvent[artifactId];
        NormalDialog(message, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                     RES_ARTIFACT, artifactId);
    }
    GiveArtifact(current_hero, point, human_player, visit);
}

void advManager::DoEventArtifact(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player, Era::AdventureVisit& visit)
{
    if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],
                         NORMAL_DIALOG_DEFAULT);
        return;
    }

    if (cell->IsCustomized() && Era::plainPickup(*cell)) {
        GiveArtifact(current_hero, point, human_player, visit, true);
        return;
    }
    if (cell->IsCustomized()) {
        DoCustomArtifact(current_hero, cell, point, human_player, visit);
        return;
    }
    if (cell->IsDefendedArtifact()) {
        FightForArtifact(current_hero, cell, point, human_player, visit);
        return;
    }

    switch (cell->GetArtifactPrice()) {
    case const_free_artifact:
        DoEventFreeArtifact(current_hero, cell, point, human_player, visit);
        break;
    case const_artifact_requires_wisdom:
        DoArtifactSkillRequirement(
            current_hero, cell, point, eSecSkillWisdom,
            (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_WISDOM_FORMAT],
            human_player, visit);
        break;
    case const_artifact_requires_leadership:
        DoArtifactSkillRequirement(
            current_hero, cell, point, eSecSkillLeadership,
            (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_LEADERSHIP_FORMAT],
            human_player, visit);
        break;
    case const_artifact_costs_2000:
        PayForArtifact(current_hero, cell, point,
                       (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_2000_FORMAT],
                       2000, 0, human_player, visit);
        break;
    case const_artifact_costs_2500:
        PayForArtifact(current_hero, cell, point,
                       (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_2500_FORMAT],
                       2500, 3, human_player, visit);
        break;
    case const_artifact_costs_3000:
        PayForArtifact(current_hero, cell, point,
                       (*AdventureEventText)[ADV_EVENT_TEXT_ARTIFACT_COST_3000_FORMAT],
                       3000, 5, human_player, visit);
        break;
    case const_artifact_defended:
        // The fight was handled before the price check.
        break;
    }
}

void do_monster_join_dialog(hero* inHero, armyGroup& monsters, bool leaveGuards);

static void show_rewards(std::string& text,
                        std::vector<type_dialog_resource>& rewards,
                        i32 threshold)
{
    if (rewards.size() >= threshold) {
        extended_dialog(text.c_str(), rewards);
        text = "";
        rewards.clear();
    }
}

// Flush a full page here so the next reward can supply its own caption.
static void add_reward(std::string& text, const std::string& alternate,
                      std::vector<type_dialog_resource>& rewards,
                      EGameResource resource, i32 qualifier)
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
bool advManager::GiveBlackBoxReward(const char* text, hero* current_hero,
    NewmapCell* cell, type_point point, bool human_player,
    BlackBoxData* BlackBox)
{
    i32 i;
    i32 experience_gained = 0;
    bool reward_given = false;
    std::string msg(text);
    std::string alternate;
    std::vector<type_dialog_resource> rewards;
    alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_REWARD_FORMAT],
                              current_hero->get_name());

    if (BlackBox->ExperienceBonus > 0) {
        experience_gained = static_cast<float>(BlackBox->ExperienceBonus)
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
        if (!current_hero->SSLevel[skill]
            && current_hero->numSSs < Era::maxSkills()) {
            current_hero->GiveSS(skill, level);
            skillGiven = true;
        } else if (current_hero->SSLevel[skill] > eMasteryNone
                   && current_hero->SSLevel[skill] < level) {
            current_hero->GiveSS(skill,
                level - current_hero->SSLevel[skill]);
            skillGiven = true;
        }
        if (skillGiven) {
            if (human_player)
                add_reward(msg, alternate, rewards, RES_SECONDARY_SKILL,
                           (skill + 1) * kNumMasteries + level - 1);
            reward_given = true;
        }
    }

    if (BlackBox->ManaBonus) {
        i32 amount;
        // Retail bug: a hero who already has more than 999 spell points is
        // set back to 999, even by a gift of spell points.
        if (BlackBox->ManaBonus + current_hero->mana > REWARD_MANA_CAP) {
            amount = REWARD_MANA_CAP - current_hero->mana;
        } else if (BlackBox->ManaBonus + current_hero->mana < 0) {
            amount = -current_hero->mana;
            alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LOSE_MANA_FORMAT],
                                      current_hero->get_name());
        } else {
            amount = BlackBox->ManaBonus;
            alternate = format_string((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_MANA_FORMAT],
                                      current_hero->get_name());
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
                    current_hero->get_name()), rewards, RES_BAD_MORALE,
                           BlackBox->MoraleBonus);
            } else {
                add_reward(msg, format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_MORALE_FORMAT],
                    current_hero->get_name()), rewards, RES_GOOD_MORALE,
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
                    current_hero->get_name()), rewards, RES_BAD_LUCK,
                           BlackBox->LuckBonus);
            } else {
                add_reward(msg, format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GAIN_LUCK_FORMAT],
                    current_hero->get_name()), rewards, RES_GOOD_LUCK,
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
                        current_hero->get_name()), rewards, EGameResource(i),
                               BlackBox->ResQty[i]);
                else
                    add_reward(msg, format_string(
                        (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LOSE_TREASURE_FORMAT],
                        current_hero->get_name()), rewards, EGameResource(i),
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
                    current_hero->get_name()), rewards, RES_ARTIFACT,
                           BlackBox->Artifacts[i]);
            artifact.type = BlackBox->Artifacts[i];
            current_hero->GiveArtifact(artifact);
            if (!human_player)
                AI_equip_artifacts(current_hero);
            reward_given = true;
        }
    }
    show_rewards(msg, rewards, 1);

    if (current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        for (i = 0; i < BlackBox->Spells.size(); i++) {
            if (akSpellTraits[BlackBox->Spells[i]].m_level
                    <= current_hero->SSLevel[eSecSkillWisdom]
                        + MAX_SPELL_LEVEL_WITHOUT_WISDOM
                && !current_hero->is_in_spellbook(BlackBox->Spells[i])) {
                if (human_player) {
                    if (rewards.size() > 0) {
                        msg = format_string(
                            (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELLS_FORMAT],
                            current_hero->get_name());
                    }
                    add_reward(msg, format_string(
                        (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_LEARN_SPELL_FORMAT],
                        current_hero->get_name()), rewards, RES_SPELL,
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
        TCreatureType type = new_creatures.armies[i];
        i32 quantity = new_creatures.numTroops[i];
        if (type == eCreatureNone)
            continue;
        if (human_player) {
            if (quantity == 1)
                alternate = format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_CREATURE_JOINS_FORMAT],
                    GetArmyName(type, CREATURE_NAME_SINGULAR), current_hero->get_name());
            else
                alternate = format_string(
                    (*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_CREATURES_JOIN_FORMAT],
                    GetArmyName(type), current_hero->get_name());
            add_reward(msg, alternate, rewards, RES_MONSTER,
                       packWords(type, quantity));
        }
        if (current_hero->heroArmy.Add(type, quantity)) {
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
            extended_dialog(msg.c_str(), rewards);
    }
    if (join_dialog_needed) {
        do_monster_join_dialog(current_hero, new_creatures, false);
    }
    if (experience_gained > 0)
        current_hero->GiveExperience(experience_gained);
    if (human_player)
        advWindow->UpdateHeroLocators();
    UpdBottomView(true, true, true);
    return reward_given;
}

BlackBoxData* advManager::get_black_box(const ExtraInfoUnion* cell) const
{
    return &map->BlackBoxList[cell->black_box_info.get_index()];
}

void advManager::DoEventBlackBox(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    BlackBoxData* BlackBox = cell->get_black_box();

    if (human_player) {
        if (!BlackBox->Message.empty())
            NormalDialog(BlackBox->Message.shown(MAP_TEXT_MESSAGE, point), NORMAL_DIALOG_DEFAULT);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_PROMPT],
                     NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    if (BlackBox->HasCustomGuardians && BlackBox->Guardians.GetNumArmies()) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GUARDED],
                         NORMAL_DIALOG_DEFAULT);
        if (DoCombat(point, current_hero, &current_hero->heroArmy,
                     NO_PLAYER, NULL, NULL, &BlackBox->Guardians))
            return;
        current_hero->CheckLevel();
    }

    if (!GiveBlackBoxReward("", current_hero, cell, point,
                            human_player, BlackBox)) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_NOTHING],
                         NORMAL_DIALOG_DEFAULT);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

void advManager::HandleMapEvent(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    BlackBoxData* BlackBox = &map->BlackBoxList[cell->event_info.get_index()];
    const char* text = BlackBox->Message.shown(MAP_TEXT_MESSAGE, point);

    if (BlackBox->HasCustomGuardians && BlackBox->Guardians.GetNumArmies()) {
        if (human_player) {
            if (!*text) {
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BLACK_BOX_GUARDED],
                             NORMAL_DIALOG_DEFAULT);
            } else {
                NormalDialog(text, NORMAL_DIALOG_DEFAULT);
                text = "";
            }
        }
        if (DoCombat(point, current_hero, &current_hero->heroArmy,
                     NO_PLAYER, NULL, NULL, &BlackBox->Guardians))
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
        CheckEndGame(END_GAME_FORCE_NONE);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(END_GAME_FORCE_NONE);
}

// Boarding costs the rest of the turn unless movement is unlimited or
// the hero wears the Admiral's Hat. The hat preserves the fraction left.
void advManager::DoEventBoat(hero* current_hero, NewmapCell* cell)
{
    boat* heroBoat = &gpGame->boatPool[cell->extraInfo];

    heroBoat->restore_cell();
    current_hero->flags |= hero::HERO_FLAG_IN_BOAT;
    current_hero->flightLevel = eMasteryInvalid;
    current_hero->waterWalkLevel = eMasteryInvalid;
    if (!(current_hero->flags & hero::HERO_FLAG_CHEAT_MOVEMENT)) {
        if (current_hero->IsWieldingArtifact(eArtifactAdmiralsHat)) {
            i32 oldMaxMovePoints = current_hero->maxMobility;
            i32 oldMovePoints = current_hero->currMobility;
            current_hero->maxMobility = current_hero->GetMobility(true);
            current_hero->currMobility =
                oldMovePoints * current_hero->maxMobility / oldMaxMovePoints;
        } else {
            current_hero->currMobility = Era::boardingMovement(*current_hero);
        }
        advWindow->UpdateHeroLocator(CURRENT_HERO_LOCATOR);
    }

    heroBoat->occupying_hero = current_hero->id;
    heroBoat->occupied = 1;
    heroBoat->playerOwner = current_hero->playerOwner;
    if (gpGame->IsLocalHuman(heroBoat->playerOwner)) {
        cursorType = BOAT;
        // Retail bug: the hero keeps its own direction. The boat is drawn
        // with the picture for its direction but mirrored for the hero's, so
        // it can point the wrong way until the next step.
        cursorDirection = heroBoat->facing;
        cursorBaseFrame = 0;
        cursorSequence = heroBoat->GetStandSequence();
        cursorVisible = true;
        CompleteDraw(false);
        UpdateScreen();
    }
}

void advManager::DoEventBorderGuard(type_point point, NewmapCell* cell,
                                    bool human_player)
{
    if (gpGame->GuardFlags[cell->objectIndex] & giCurPlayerBit) {
        if (human_player) {
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BORDER_GUARD_PROMPT],
                         NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        }
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    } else if (human_player) {
        ObjectMessage((*AdventureEventText)[
                          ADV_EVENT_TEXT_BORDER_GUARD_DENIED]);
    }
}

// The gate checks the same key as the guard but stays in place.
void advManager::DoEventBorderGate(type_point, NewmapCell* cell,
                                   bool humanPlayer)
{
    if (!(gpGame->GuardFlags[cell->objectIndex]
          & giCurPlayerBit)) {
        if (humanPlayer)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_BORDER_GUARD_DENIED]);
    }
}

void advManager::DoEventBorderTent(NewmapCell* cell,
                                   bool human_player)
{
    if (gpGame->GuardFlags[cell->objectIndex]
        & giCurPlayerBit) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BORDER_TENT_VISITED],
                         NORMAL_DIALOG_DEFAULT);
    } else {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_BORDER_TENT]);
        gpGame->GuardFlags[cell->objectIndex] |= giCurPlayerBit;
    }
}

void advManager::DoEventBouy(hero* current_hero, NewmapCell* cell,
                             bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_BUOY) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_BUOY_VISITED]);
    } else {
        current_hero->flags |= hero::HERO_FLAG_VISITED_BUOY;
        current_hero->moraleBonus += 1;
        gpGame->SetInfoFlag(BuoyInfo, giCurPlayer);
        if (human_player)
            ObjectMessage((*AdventureEventText)[
                              ADV_EVENT_TEXT_BUOY],
                          RES_GOOD_MORALE, 0);
    }
}

void advManager::DoEventCloverField(hero* current_hero,
                                    NewmapCell* cell,
                                    bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_CLOVER_FIELD) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_CLOVER_FIELD_VISITED]);
    } else {
        current_hero->flags |= hero::HERO_FLAG_VISITED_CLOVER_FIELD;
        gpGame->SetInfoFlag(CloverFieldInfo, giCurPlayer);
        current_hero->luckBonus += 2;
        current_hero->currMobility = 0;
        if (human_player)
            ObjectMessage((*AdventureEventText)[
                              ADV_EVENT_TEXT_CLOVER_FIELD],
                          RES_GOOD_LUCK, 0);
    }
}

void advManager::DoEventCampfire(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    i32 qty = cell->GetCampfireSize();
    EGameResource resource = cell->GetCampfireResource();
    i32 bars = Era::takeMithril(current_hero,cell);

    if (human_player && bars) {
        std::vector<type_dialog_resource> pictures;
        Era::addPicture(pictures, GOLD, qty * CAMPFIRE_GOLD_PER_RESOURCE);
        Era::showMithril((*AdventureEventText)[ADV_EVENT_TEXT_CAMPFIRE], bars, pictures, false);
    } else if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_CAMPFIRE],
                      GOLD, qty * CAMPFIRE_GOLD_PER_RESOURCE, resource, qty);
    current_hero->GiveResource(GOLD, qty * CAMPFIRE_GOLD_PER_RESOURCE);
    if (!bars)
        current_hero->GiveResource(resource, qty);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
    if (human_player) {
        SetEnvironmentOrigin(current_hero->get_location(), 1);
    }
}

void advManager::DoEventIdol(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if ((current_hero->flags & hero::HERO_FLAG_IDOL_LUCK)
        || (current_hero->flags & hero::HERO_FLAG_IDOL_MORALE)) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_IDOL_VISITED]);
    } else {
        if (gpGame->day == DAY_OF_WEEK_SUNDAY) {
            if (human_player)
                ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_IDOL],
                              RES_GOOD_LUCK, 0, RES_GOOD_MORALE, 0);
            current_hero->luckBonus++;
            current_hero->moraleBonus++;
            current_hero->flags |= hero::HERO_FLAG_IDOL_LUCK;
            current_hero->flags |= hero::HERO_FLAG_IDOL_MORALE;
        } else if (gpGame->day & 1) {
            if (human_player)
                ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_IDOL],
                              RES_GOOD_LUCK, 0);
            current_hero->luckBonus++;
            current_hero->flags |= hero::HERO_FLAG_IDOL_LUCK;
        } else {
            if (human_player)
                ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_IDOL],
                              RES_GOOD_MORALE, 0);
            current_hero->moraleBonus++;
            current_hero->flags |= hero::HERO_FLAG_IDOL_MORALE;
        }
        gpGame->SetInfoFlag(IdolOfFortuneInfo, giCurPlayer);
    }
}

void advManager::DoEventCoverOfDarkness(NewmapCell* cell, type_point point,
                                        bool human_player)
{
    if (human_player) {
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_COVER_OF_DARKNESS]);
    }

    if (gbRemoteOn) {
        CResetVisibilityMsg msg(point, giCurPlayer, COVER_OF_DARKNESS_RADIUS);
        TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
    }
    gpGame->ResetVisibility(point.x, point.y, point.z, giCurPlayer,
                            COVER_OF_DARKNESS_RADIUS);
    gpGame->ResetAllPlayerVisibility();
    CompleteDraw(false);
    UpdateScreen();
}

void advManager::DoEventCreatureBank(hero* current_hero, NewmapCell* cell,
                                     type_point point, bool human_player)
{
    Era::GodVisit god(current_hero, *cell, human_player);
    if (god.over())
        return;
    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->creature_bank_info.empty) {
        if (human_player) {
            const std::string dialog_text = Era::bankMessage(*cell, Era::BankPlundered,
                (*AdventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_EMPTY_FORMAT]);
            ObjectMessage(dialog_text.c_str());
        }
        return;
    }

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        UpdBottomView(false, true, true);
        if (!Era::askBank(*cell, (*AdventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_PROMPT_FORMAT]))
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

// With object messages in the status panel a dwelling skips its "recruit
// here?" question and goes on as if the player said yes, unless its
// first creature is of the lowest level and waiting: those join for
// free, so the answer still matters. The recruit window that follows
// can be cancelled as before.
bool advManager::RecruitsWithoutAsking(TAdventureObjectType dwelling,
                                       const generator& creatures)
{
    if (!ObjectMessagesInPanel())
        return false;
    if (dwelling != CREATURE_GENERATOR_1 && dwelling != CREATURE_GENERATOR_4)
        return false;
    const i32 lowestLevel = 0;
    const TCreatureType first = creatures.type[0];
    if (first < 0 || first >= kNumCreatureAndSiegeWeaponTypes)
        return false;
    return akCreatureTypeTraits[first].level != lowestLevel
        || creatures.population[0] == 0;
}

// Recheck ownership after the fight. Free creatures can join immediately.
// The recruit window handles the higher-level creatures.
void advManager::DoEventCreatureGenerator(hero* current_hero, NewmapCell* cell,
                                          type_point point, bool human_player)
{
    i32 index;
    i32 generatorId;
    generator* currentGenerator;
    const char* generator_name;

    index = cell->objectIndex;
    generator_name = Era::dwellingName(cell->type, index);

    generatorId = gpGame->GetGeneratorId(point.x, point.y, point.z);
    currentGenerator = &gpGame->generatorPool[generatorId];
    if (currentGenerator->get_owner() == giCurPlayer) {
        Era::UpgradeVisit visit = { generator_name };
        for (i32 offer = 0; offer < GENERATOR_CREATURE_SLOTS; ++offer)
            visit.creatures[offer] = currentGenerator->type[offer];
        visit.offer(current_hero, human_player);
    }
    RecruitAtDwelling(current_hero, cell, point, human_player, generatorId, generator_name);
}

// The visit itself, without the rules before and after it.
void advManager::RecruitAtDwelling(hero* current_hero, NewmapCell* cell, type_point point,
                                   bool human_player, i32 generatorId, const char* generator_name)
{
    TAdventureObjectType generator_count = cell->type;
    generator* currentGenerator = &gpGame->generatorPool[generatorId];

    if (!gpGame->OnSameTeam(currentGenerator->get_owner(), giCurPlayer)) {
        if (currentGenerator->guards.HasCreatures()) {
            if (human_player) {
                std::string prompt;
                TCreatureType guard_type;
                i32 guard_qty;
                i32 i;
                for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
                    if (currentGenerator->guards.armies[i] != eCreatureNone)
                        break;
                }
                guard_type = currentGenerator->guards.armies[i];
                guard_qty = currentGenerator->guards.get_creature_total();
                OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
                UpdBottomView(false, true, true);
                prompt = Era::fillText(
                    (*GameText)[GENERAL_TEXT_GUARDED_OBJECT_PROMPT_FORMAT], generator_name,
                    armyGroup::GetArmySizeName(guard_qty, ARMY_SIZE_GUARD),
                    GetArmyName(guard_type));
                NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                    return;
            } else if (AI_value_of_event(current_hero, point) <= 0) {
                return;
            }
            if (DoCombat(point, current_hero, &current_hero->heroArmy,
                         NO_PLAYER, NULL, NULL, &currentGenerator->guards))
                return;
        }
    }
    if (!gpGame->OnSameTeam(currentGenerator->get_owner(),
                            giCurPlayer))
        gpGame->ClaimGenerator(generatorId, giCurPlayer);

    if (human_player
        && !RecruitsWithoutAsking(generator_count, *currentGenerator)) {
        std::string prompt;
        switch (generator_count) {
        case CREATURE_GENERATOR_1:
            prompt = Era::fillText((*AdventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_ONE_FORMAT],
                    generator_name,
                    GetArmyName(currentGenerator->type[0]));
            break;
        case CREATURE_GENERATOR_4: {
            const char* names[GENERATOR_CREATURE_SLOTS];
            for (i32 i = 0; i < GENERATOR_CREATURE_SLOTS; ++i) {
                const TCreatureType creature = currentGenerator->type[i];
                names[i] = creature == eCreatureNone ? "" : GetArmyName(creature);
            }
            prompt = Era::fillText((*AdventureEventText)[ADV_EVENT_TEXT_DWELLING_RECRUIT_MULTIPLE_FORMAT],
                                   generator_name, names[0], names[1], names[2], names[3]);
            break;
        }
        default:
            // Only single and four-creature dwellings have recruitment prompts.
            break;
        }
        NormalDialog(prompt.c_str(), NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    } else if (human_player) {
        gpMouseManager->ShowPointer(true);
    }

    if (human_player) {
        if (currentGenerator->get_owner() == giCurPlayer) {
            bool canRecruit = false;
            i32 i;
            std::string result;
            for (i = 0; i < GENERATOR_CREATURE_SLOTS; i++) {
                TCreatureType creature = currentGenerator->type[i];
                if (creature == eCreatureNone)
                    continue;

                if (akCreatureTypeTraits[creature].level != 0) {
                    canRecruit = true;
                    continue;
                }

                if (currentGenerator->population[i] == 0) {
                    result += Era::fillText((*GameText)[GENERAL_TEXT_NO_CREATURES_TO_RECRUIT_FORMAT],
                        akCreatureTypeTraits[creature].m_plural_name);
                    continue;
                }

                const i32 amount = currentGenerator->population[i];
                if (!Era::recruitFree(*currentGenerator, i, current_hero->heroArmy)) {
                    result += Era::fillText((*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                        GetArmyName(creature, amount));
                    continue;
                }

                // GEM says nothing about creatures that join for free.
                if (!Era::shortMessages())
                    result += Era::fillText((*GameText)[GENERAL_TEXT_CREATURES_JOIN_FORMAT],
                        Era::numberText(amount), GetArmyName(creature, amount));
            }

            if (result.length() > 0)
                NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT);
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

void advManager::DoEventDefenseTower(hero* current_hero, NewmapCell* cell,
                                     bool human_player)
{
    if (current_hero->DefenseTowerFlags & (1 << cell->extraInfo)) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_DEFENSE_TOWER_VISITED]);
    } else {
        if (human_player) {
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_DEFENSE_TOWER],
                          RES_PRIMARY_SKILL_DEFENSE, 1);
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
    if (cell->creature_bank_info.empty && human_player) {
        ObjectMessage((*GameText)[GENERAL_TEXT_DRAGON_CITY_EMPTIED]);
        return;
    }

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        UpdBottomView(false, true, true);
        if (!Era::askBank(*cell, (*AdventureEventText)[ADV_EVENT_TEXT_DRAGON_CITY_PROMPT]))
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }
    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

void advManager::DoEventFaerieRing(hero* current_hero,
                                   NewmapCell* cell,
                                   bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_FAERIE_RING) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FAERIE_RING_VISITED]);
    } else {
        if (human_player)
            ObjectMessage((*AdventureEventText)[
                              ADV_EVENT_TEXT_FAERIE_RING],
                          RES_GOOD_LUCK, Era::plugins() ? 2 : 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_FAERIE_RING;
        gpGame->SetInfoFlag(FaerieRingInfo, giCurPlayer);
        current_hero->luckBonus += 1;
    }
}

void advManager::DoEventFlotsam(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    switch (cell->extraInfo) {
    case FLOTSAM_NOTHING:
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FLOTSAM_NOTHING]);
        break;
    case FLOTSAM_WOOD:
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FLOTSAM_WOOD], WOOD, 5);
        current_hero->GiveResource(WOOD, 5);
        break;
    case FLOTSAM_WOOD_AND_GOLD:
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FLOTSAM_WOOD_AND_GOLD],
                          WOOD, 5, GOLD, 200);
        current_hero->GiveResource(WOOD, 5);
        current_hero->GiveResource(GOLD, 200);
        break;
    case FLOTSAM_LARGE:
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FLOTSAM_LARGE],
                          WOOD, 10, GOLD, 500);
        current_hero->GiveResource(WOOD, 10);
        current_hero->GiveResource(GOLD, 500);
        break;
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

void advManager::DoEventFountain(hero* current_hero, NewmapCell* cell,
                                 bool human_player)
{
    cell->SetCellVisited(current_hero->playerOwner);
    if ((current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_MINUS_1)
        || (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_1)
        || (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_2)
        || (current_hero->flags & hero::HERO_FLAG_FOUNTAIN_LUCK_PLUS_3)) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE_VISITED]);
        return;
    }

    if (human_player) {
        if (cell->fountain_of_fortune_info.luck_bonus > 0)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE],
                          RES_GOOD_LUCK, 0);
        else
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_FORTUNE],
                          RES_BAD_LUCK, 0);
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

void advManager::DoEventFountainOfYouth(hero* current_hero, NewmapCell* cell,
                                        bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_YOUTH_VISITED]);
        return;
    }
    if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_FOUNTAIN_OF_YOUTH], RES_GOOD_MORALE, 0);
    gpGame->SetInfoFlag(FountainOfYouthInfo, giCurPlayer);
    current_hero->flags |= hero::HERO_FLAG_VISITED_FOUNTAIN_OF_YOUTH;
    current_hero->moraleBonus++;
    current_hero->maxMobility += FOUNTAIN_OF_YOUTH_MOVEMENT;
    current_hero->currMobility += FOUNTAIN_OF_YOUTH_MOVEMENT;
    if (human_player)
        advWindow->UpdateHeroLocators();
}

void advManager::DoEventGarden(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    if (current_hero->GardenOfRevelationFlags & (1 << cell->extraInfo)) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_GARDEN_VISITED]);
    } else {
        if (human_player) {
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_GARDEN],
                          RES_PRIMARY_SKILL_KNOWLEDGE, 1);
        }
        current_hero->AdjustPrimarySkill(ePriSkillKnowledge, 1);
        gpGame->SetInfoFlag(GardenOfRevelationInfo, giCurPlayer);
        current_hero->GardenOfRevelationFlags |= 1 << cell->extraInfo;
    }
}

// Order spells by descending level, then by name.
class spell_level_order {
public:
    bool operator()(SpellID first, SpellID second) const
    {
        if (akSpellTraits[first].m_level == akSpellTraits[second].m_level)
            return strcmp(akSpellTraits[first].m_name,
                          akSpellTraits[second].m_name) < 0;
        return akSpellTraits[first].m_level > akSpellTraits[second].m_level;
    }
};

void AI_friendly_hero_meeting(hero* current_hero, hero* second_hero);

static void appendScholarSpells(std::string& msg, std::vector<type_dialog_resource>& icons,
                                const std::vector<SpellID>& spells, i32 iconCount)
{
    for (i32 i = 0; i < spells.size(); ++i) {
        if (i < iconCount) {
            type_dialog_resource icon;
            icon.resource = RES_SPELL;
            icon.qualifier = spells[i];
            icons.push_back(icon);
        }
        if (i > 0) {
            if (i == spells.size() - 1)
                msg += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                msg += ", ";
        }
        msg += akSpellTraits[spells[i]].m_name;
    }
}

// The better Scholar goes first. The recipient's Wisdom also limits the
// spell level each hero can learn.
static void exchange_spells(hero* first_hero, hero* second_hero, bool silent = false)
{
    const i32 magic_scholar_level = max(
        Era::teachLevel(first_hero),Era::teachLevel(second_hero));
    SpellID spell;
    std::vector<SpellID> spells_learned;
    std::vector<SpellID> spells_taught;

    if (Era::teachLevel(first_hero)<Era::teachLevel(second_hero))
        std::swap(first_hero, second_hero);

    if (magic_scholar_level <= 0
        || !first_hero->IsWieldingArtifact(eArtifactSpellbook)
        || !second_hero->IsWieldingArtifact(eArtifactSpellbook))
        return;

    const i32 firstSpellLevel = min(magic_scholar_level,
        first_hero->SSLevel[eSecSkillWisdom] + MAX_SPELL_LEVEL_WITHOUT_WISDOM);
    const i32 secondSpellLevel = min(magic_scholar_level,
        second_hero->SSLevel[eSecSkillWisdom] + MAX_SPELL_LEVEL_WITHOUT_WISDOM);

    for (spell = eSpellSummonBoat; spell < kNumSpells;
         spell = static_cast<SpellID>(spell + 1)) {
        const bool firstKnows = first_hero->is_in_spellbook(spell);
        const bool secondKnows = second_hero->is_in_spellbook(spell);
        if (firstKnows == secondKnows)
            continue;
        const i32 levelLimit = firstKnows ? secondSpellLevel : firstSpellLevel;
        if (akSpellTraits[spell].m_level > levelLimit)
            continue;

        hero* recipient = firstKnows ? second_hero : first_hero;
        recipient->AddSpell(spell);
        if (!silent && gpCurPlayer->IsLocalHuman()) {
            if (firstKnows)
                spells_taught.push_back(spell);
            else
                spells_learned.push_back(spell);
        }
    }

    if (spells_learned.size() + spells_taught.size() == 0)
        return;

    std::string msg;
    std::vector<type_dialog_resource> spells_exchanged;
    type_dialog_resource spell_info;

    msg = format_string((*GameText)[GENERAL_TEXT_SCHOLAR_MAGIC_INTRO_FORMAT], first_hero->get_name());
    spell_info.resource = RES_SECONDARY_SKILL;
    spell_info.qualifier = (eSecSkillMagicScholar + 1) * kNumMasteries
                         + first_hero->SSLevel[eSecSkillMagicScholar] - 1;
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

    const i32 maxIcons = TNormalDialogInfo::NORMAL_DIALOG_ICON_COUNT - 1;
    i32 learnedIconCount = 4;
    i32 taughtIconCount = 3;

    learnedIconCount = max(learnedIconCount, maxIcons - spells_taught.size());
    taughtIconCount = max(taughtIconCount, maxIcons - spells_learned.size());

    if (spells_learned.size() > 0) {
        // The Chinese translation names the teacher before the learned spells.
        // The English message names the teacher after the list.
        msg += (*GameText)[GENERAL_TEXT_LEARNS_FRAGMENT];
        appendScholarSpells(msg, spells_exchanged, spells_learned, learnedIconCount);
        msg += format_string((*GameText)[GENERAL_TEXT_FROM_HERO_FORMAT], second_hero->get_name());
    }

    if (spells_taught.size() > 0) {
        if (spells_learned.size() > 0) {
            msg += ",";
            msg += (*GameText)[GENERAL_TEXT_LIST_AND];
        }
        msg += (*GameText)[GENERAL_TEXT_TEACHES_FRAGMENT];
        appendScholarSpells(msg, spells_exchanged, spells_taught, taughtIconCount);
        msg += format_string((*GameText)[GENERAL_TEXT_TO_HERO_FORMAT], second_hero->get_name());
    }

    msg += ".";
    extended_dialog(msg.c_str(), spells_exchanged);
}

// In ERA the Scholar skill also works between the two heroes of a town.
void Era::townLesson(hero* first, hero* second)
{
    if (plugins() && first && second)
        exchange_spells(first, second, true);
}

void advManager::do_event_hero(hero* current_hero, NewmapCell* cell,
                             type_point point, bool human_player)
{
    // At 0x4A2476 the target may have changed since the visit began.
    // Skip the meeting before the moving hero is put back on the map.
    if (Era::plugins() && (!current_hero || cell->extraInfo >= kNumHeroes ||
                           cell->GetHeroId() == current_hero->id))
        return;
    DemobilizeCurrHero();

    hero* target_hero = gpGame->GetHero(cell->GetHeroId());
    if (human_player || target_hero->belongs_to_human()) {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
    }

    if (gpGame->OnSameTeam(target_hero->playerOwner, giCurPlayer)) {
        if (!Era::heroesMeet(*current_hero, *target_hero, human_player))
            return;
        exchange_spells(current_hero, target_hero);
        if (human_player)
            HeroSwap(current_hero, target_hero);
        else
            AI_friendly_hero_meeting(current_hero, target_hero);
        Era::heroesMet(*current_hero, *target_hero, human_player);
        return;
    }

    if (Era::covered(target_hero))
        return;

    i32 townId = gpGame->GetTownId(point.x, point.y, point.z);
    if (townId >= 0) {
        TownEvent(cell, point, human_player);
        return;
    }

    DoCombat(point, current_hero, &current_hero->heroArmy, target_hero->playerOwner, NULL,
             target_hero, &target_hero->heroArmy);
}

void advManager::DoEventLeanTo(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    i16 itemId = cell->GetItemId();

    if (cell->GetLeanToAmount() == 0) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_LEAN_TO_EMPTY]);
        gpCurPlayer->LeanToFlags |= 1 << itemId;
    } else {
        i16 amount = cell->GetLeanToAmount();
        EGameResource resource = cell->GetLeanToResource();
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_LEAN_TO],
                          resource, amount);
        current_hero->GiveResource(resource, amount);
        cell->SetLeanTo(itemId, 0, WOOD);
        gpCurPlayer->LeanToFlags |= 1 << itemId;
    }
}

void advManager::DoEventLibrary(hero* current_hero, NewmapCell* cell,
                                bool human_player)
{
    u32 visit = 1 << cell->extraInfo;

    if (current_hero->LibraryFlags & visit) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_LIBRARY_VISITED]);
        return;
    }
    if (current_hero->Level + current_hero->SSLevel[eSecSkillDiplomacy]
            * LIBRARY_LEVELS_PER_DIPLOMACY >= LIBRARY_REQUIRED_LEVEL) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_LIBRARY]);
        current_hero->AdjustPrimarySkill(ePriSkillAttack, 2);
        current_hero->AdjustPrimarySkill(ePriSkillDefense, 2);
        current_hero->AdjustPrimarySkill(ePriSkillKnowledge, 2);
        current_hero->AdjustPrimarySkill(ePriSkillPower, 2);
        gpGame->SetInfoFlag(LibraryInfo, giCurPlayer);
        current_hero->LibraryFlags |= visit;
        return;
    }
    if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_LIBRARY_UNWORTHY]);
}

void advManager::DoEventLighthouse(NewmapCell* cell,
                                   bool human_player)
{
    if (gpGame->OnSameTeam(gpGame->minePool[cell->extraInfo].playerOwner,
                           giCurPlayer))
        return;
    if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_LIGHTHOUSE]);
    gpGame->ClaimMine(cell->extraInfo, giCurPlayer,
                      const_normal_action);
}

TPrimarySkill AI_ChooseMagicSkill(hero* current_hero);

void advManager::DoEventMagicSchool(hero* current_hero, NewmapCell* cell,
                                    type_point point, bool human_player)
{
    if (current_hero->MagicSchoolFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_VISITED],
                         NORMAL_DIALOG_DEFAULT);
        return;
    }

    gpGame->SetInfoFlag(MagicSchoolInfo, giCurPlayer);
    if (gpCurPlayer->resources[GOLD] < SCHOOL_TUITION_GOLD) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_NO_GOLD],
                         NORMAL_DIALOG_DEFAULT);
        return;
    }

    TPrimarySkill skill = ePriSkillPower;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SCHOOL_CHOOSE],
                     NORMAL_DIALOG_CHOOSE_OPTIONAL, DIALOG_CENTER, DIALOG_CENTER,
                     RES_PRIMARY_SKILL_POWER, 1, RES_PRIMARY_SKILL_KNOWLEDGE, 1);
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
    gpCurPlayer->resources[GOLD] -= SCHOOL_TUITION_GOLD;
}

// The status panel of a spell point refill: the label over the mana
// picture with the points gained.
static TObjectPanelMessage spell_points_panel(i32 gained)
{
    TObjectPanelMessage panel(TObjectPanelMessage::LAYOUT_ICONS,
                              (*GameText)[GENERAL_TEXT_SPELL_POINTS_LABEL],
                              RES_MANA, gained);
    panel.icons[0].m_text = format_string("+%d", gained);
    return panel;
}

// The status panel of a visit that teaches nothing: the message's first
// line over the name of the spell or skill on offer.
static TObjectPanelMessage refusal_panel(const char* text,
                                         EGameResource resource,
                                         i32 qualifier)
{
    return TObjectPanelMessage(TObjectPanelMessage::LAYOUT_CAPTION,
                               TObjectPanelMessage::FirstLine(text).c_str(),
                               resource, qualifier);
}

void advManager::DoEventMagicSpring(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    gpGame->SetInfoFlag(MagicSpringInfo, giCurPlayer);
    gpCurPlayer->MagicSpringFlags |= 1 << cell->GetItemId();

    if (!cell->MagicSpringIsFull()) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING_EMPTY]);
        return;
    }

    i32 cap = current_hero->GetMaxMana() * 2;
    if (current_hero->mana >= cap) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING_NO_ROOM]);
    } else {
        if (human_player) {
            const TObjectPanelMessage panel =
                spell_points_panel(cap - current_hero->mana);
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_SPRING],
                          const_no_resource, 0, const_no_resource, 0, &panel);
        }
        current_hero->mana = cap;
        cell->FillMagicSpring(false);
    }
    if (human_player)
        advWindow->UpdateHeroLocators();
    UpdBottomView(true, true, true);
}

void advManager::DoEventMagicWell(hero* current_hero, NewmapCell* cell,
                                  bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_MAGIC_WELL) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL_VISITED]);
        return;
    }

    cell->extraInfo = 0;
    i32 cap = current_hero->GetMaxMana();
    if (current_hero->mana >= cap) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL_NO_ROOM]);
    } else {
        if (human_player) {
            const TObjectPanelMessage panel =
                spell_points_panel(cap - current_hero->mana);
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MAGIC_WELL],
                          const_no_resource, 0, const_no_resource, 0, &panel);
        }
        current_hero->flags |= hero::HERO_FLAG_VISITED_MAGIC_WELL;
        current_hero->mana = static_cast<i16>(cap);
    }
    gpGame->SetInfoFlag(MagicWellInfo, giCurPlayer);
    if (human_player)
        advWindow->UpdateHeroLocators();
    UpdBottomView(true, true, true);
}

void advManager::DoEventMercenaryCamp(hero* current_hero, NewmapCell* cell,
                                      bool human_player)
{
    if (current_hero->MercCampFlags & (1 << cell->extraInfo)) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MERC_CAMP_VISITED]);
    } else {
        if (human_player) {
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MERC_CAMP],
                          RES_PRIMARY_SKILL_ATTACK, 1);
        }
        current_hero->AdjustPrimarySkill(ePriSkillAttack, 1);
        gpGame->SetInfoFlag(MercCampInfo, giCurPlayer);
        current_hero->MercCampFlags |= 1 << cell->extraInfo;
    }
}

void advManager::DoEventMermaid(hero* current_hero, NewmapCell* cell,
                                bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_MERMAID) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MERMAID_VISITED]);
    } else {
        if (human_player)
            ObjectMessage((*AdventureEventText)[
                              ADV_EVENT_TEXT_MERMAID],
                          RES_GOOD_LUCK, 0);
        current_hero->flags |= hero::HERO_FLAG_VISITED_MERMAID;
        gpGame->SetInfoFlag(MermaidInfo, giCurPlayer);
        current_hero->luckBonus += 1;
    }
}

void advManager::DoEventMine(NewmapCell* cell, hero* current_hero,
                             type_point point, bool human)
{
    mine* current_mine = &gpGame->minePool[cell->extraInfo];
    i32 owner = current_mine->playerOwner;
    if (gpGame->OnSameTeam(owner, giCurPlayer)) {
        if (owner == giCurPlayer && human)
            do_monster_join_dialog(current_hero, current_mine->m_guards, true);
        return;
    }

    if (current_mine->m_guards.HasCreatures()) {
        if (human) {
            OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
            UpdBottomView(false, true, true);
            // GEM uses one text for every guard.
            if (current_mine->playerOwner < 0 && !Era::shortMessages())
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MINE_GUARDED_PROMPT],
                             NORMAL_DIALOG_YESNO);
            else
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MINE_DEFENDED_PROMPT],
                             NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (current_mine->playerOwner < 0
            && current_mine->m_guards.GetNumArmies() == 1) {
            // Retail bug: this expects the only stack in the first slot. A
            // defeated player's mine keeps its guards, and that player could
            // put them in any slot. The battle is then against nobody, and
            // the mine falls without a fight.
            i32 guard_count = current_mine->m_guards.numTroops[0];
            i32 result = CombatMonsterEvent(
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
                ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MINE_CLEARED]);
        } else if (DoCombat(point, current_hero, &current_hero->heroArmy,
                            current_mine->playerOwner, NULL, NULL,
                            &current_mine->m_guards)) {
            return;
        }
        current_hero->restore_cell();
    }

    if (human) {
        i32 type = current_mine->type;
        ObjectMessage(gMineEventText[type], type, -gMineCharacteristics[type]);
    }
    gpGame->ClaimMine(cell->extraInfo, giCurPlayer, const_normal_action);
}

void advManager::DoEventMysticalGarden(hero* current_hero, NewmapCell* cell,
                                       bool human_player)
{
    // Even an empty garden counts as visited.
    EGameResource resource = cell->GetGardenResource();
    gpCurPlayer->MysticalGardenFlags |= 1 << cell->GetItemId();

    if (!cell->GardenIsFull()) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MYSTICAL_GARDEN_EMPTY]);
        return;
    }

    i16 amount;
    if (resource == GOLD)
        amount = 500;
    else
        amount = 5;
    if (human_player) {
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_MYSTICAL_GARDEN], resource, amount);
    }
    current_hero->GiveResource(resource, amount);
    cell->SetGardenEmpty();
}

void advManager::DoEventOasis(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_OASIS) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_OASIS_VISITED]);
        return;
    }
    if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_OASIS], RES_GOOD_MORALE, 0);
    current_hero->flags |= hero::HERO_FLAG_VISITED_OASIS;
    gpGame->SetInfoFlag(OasisInfo, giCurPlayer);
    current_hero->moraleBonus++;
    current_hero->maxMobility += OASIS_MOVEMENT;
    current_hero->currMobility += OASIS_MOVEMENT;
    if (human_player)
        advWindow->UpdateHeroLocators();
}

void advManager::DoEventPowerSchool(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (current_hero->PowerSchoolFlags & (1 << cell->extraInfo)) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_POWER_SCHOOL_VISITED]);
    } else {
        if (human_player) {
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_POWER_SCHOOL],
                          RES_PRIMARY_SKILL_POWER, 1);
        }
        current_hero->AdjustPrimarySkill(ePriSkillPower, 1);
        gpGame->SetInfoFlag(PowerSchoolInfo, giCurPlayer);
        current_hero->PowerSchoolFlags |= 1 << cell->extraInfo;
    }
}

void advManager::DoEventPrison(hero* current_hero, NewmapCell* cell,
                               type_point point, bool human_player)
{
    THeroID heroID = cell->GetHeroId();
    if (gpGame->heroAllocInfo[heroID]
            != hero::HERO_AVAILABILITY_PRISON) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_PRISON_EMPTY],
                         NORMAL_DIALOG_DEFAULT);
        EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        return;
    }

    if (gpCurPlayer->numHeroes >= Era::maxHeroes()) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_PRISON_HERO_LIMIT],
                         NORMAL_DIALOG_DEFAULT);
        return;
    }

    if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_PRISON_RESCUE]);

    bool OldColorCycling = ColorCyclingEnabled;
    ColorCyclingEnabled = false;
    bool OldAnimCtrPaused = animCtrPaused;
    animCtrPaused = true;
    CompleteDraw(false);
    UpdateScreen();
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
    prisoner->UncoverSurroundings();
    Era::lookAround(prisoner);

    FizzleCenter(FIZZLE_SOUND_PICKUP);
    animCtrPaused = OldAnimCtrPaused;
    ColorCyclingEnabled = OldColorCycling;

    CMCRecruitHero change(heroID, point, giCurPlayer);
    SendMapChange(&change);
    advWindow->UpdateHeroLocators();
}

// Victory clears the guards even if the hero cannot learn the spell.
void advManager::do_event_pyramid(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_PYRAMID_PROMPT],
                     NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (!cell->pyramid_is_guarded()) {
        if (human_player) {
            const TObjectPanelMessage panel(TObjectPanelMessage::LAYOUT_ICONS,
                format_string("{%s}", gQuickViewText[PYRAMID]).c_str(),
                RES_BAD_LUCK, 0, RES_BAD_LUCK, 0);
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_PYRAMID_ROBBED],
                          RES_BAD_LUCK, 0, RES_BAD_LUCK, 0, &panel);
        }
        if (!(current_hero->flags & hero::HERO_FLAG_EMPTY_PYRAMID)) {
            current_hero->flags |= hero::HERO_FLAG_EMPTY_PYRAMID;
            current_hero->luckBonus -= 2;
        }
        return;
    }

    i32 gold_golems = PYRAMID_GOLD_GOLEMS;
    if (CombatMonsterEvent(current_hero, eCreatureGoldGolem, &gold_golems, cell, point,
                           eCreatureDiamondGolem, PYRAMID_DIAMOND_GOLEMS, 2,
                           eCreatureNone, 0, 0))
        return;
    current_hero->CheckLevel();

    char cText[500];
    SpellID spell = cell->get_pyramid_spell();
    sprintf(cText, Era::plugins() ? "%s{%s}." : "%s'%s'.",
            (*AdventureEventText)[ADV_EVENT_TEXT_PYRAMID_SPELL_PREFIX],
            akSpellTraits[spell].m_name);
    cell->set_pyramid(false, spell);

    if (!current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        if (human_player) {
            strcat(cText, (*AdventureEventText)[
                              ADV_EVENT_TEXT_PYRAMID_NO_SPELLBOOK_SUFFIX]);
            NormalDialog(cText, NORMAL_DIALOG_DEFAULT);
        }
    } else if (akSpellTraits[spell].m_level
               > current_hero->SSLevel[eSecSkillWisdom]
                   + MAX_SPELL_LEVEL_WITHOUT_WISDOM) {
        if (human_player) {
            strcat(cText, (*AdventureEventText)[
                              ADV_EVENT_TEXT_PYRAMID_NO_WISDOM_SUFFIX]);
            NormalDialog(cText, NORMAL_DIALOG_DEFAULT);
        }
    } else {
        current_hero->AddSpell(spell);
        if (human_player)
            NormalDialog(cText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_SPELL, spell);
    }
}

void advManager::DoEventRallyFlag(hero* current_hero, NewmapCell* cell,
                                  bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_RALLY_FLAG) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_RALLY_FLAG_VISITED]);
        return;
    }
    if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_RALLY_FLAG],
                      RES_GOOD_MORALE, 0, RES_GOOD_LUCK, 0);
    current_hero->flags |= hero::HERO_FLAG_VISITED_RALLY_FLAG;
    gpGame->SetInfoFlag(RallyFlagInfo, giCurPlayer);
    current_hero->moraleBonus++;
    current_hero->luckBonus++;
    current_hero->maxMobility += RALLY_FLAG_MOVEMENT;
    current_hero->currMobility += RALLY_FLAG_MOVEMENT;
    advWindow->UpdateHeroLocators(KEEP_LOCATOR_TOP, false, false);
    if (human_player)
        advWindow->UpdateHeroLocators();
    UpdBottomView(true, true, true);
}

void advManager::DoEventRefugeeCamp(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (!human_player && cell->extraInfo == 0)
        return;
    if (cell->extraInfo) {
        Era::UpgradeVisit visit = { gQuickViewText[cell->type], {cell->objectIndex, eCreatureNone, eCreatureNone, eCreatureNone} };
        visit.offer(current_hero, human_player);
    }
    if (human_player) {
        if (cell->extraInfo == 0) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_REFUGEE_CAMP_EMPTY_FORMAT],
                    gQuickViewText[cell->type]);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT);
            return;
        }
        // With object messages in the status panel the camp opens its
        // recruit window without asking.
        if (ObjectMessagesInPanel()) {
            gpMouseManager->ShowPointer(true);
        } else {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_REFUGEE_CAMP_RECRUIT_FORMAT],
                    gQuickViewText[cell->type],
                    GetArmyName(cell->GetCreatureType()));
            NormalDialog(gText, NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                return;
        }
    }

    cell->extraInfo = RecruitEvent(current_hero,
        cell->GetCreatureType(), cell->extraInfo);
}

static void resourceNotice(advManager& manager, i32 type, i32 amount)
{
    char prompt[200];
    strcpy(prompt, type == Era::CatalogResourceMithril ? "Mithril" : gResourceNames[type]);
    prompt[0] = tolower(prompt[0]);
    sprintf(gText, (*AdventureEventText)[ADV_EVENT_TEXT_RESOURCE_PICKUP_FORMAT], prompt);
    manager.BVResMsg(gText, type, amount);
}

static void receiveResource(advManager& manager, NewmapCell* cell, hero* current_hero,
                            type_point point, bool human_player, Era::AdventureVisit& visit)
{
    // Guards, consent and level-ups precede any quote. A declined or
    // invalidated choice leaves the reward and Collector progress alone.
    if (!visit.preparePile(current_hero, cell))
        return;
    const bool taken = Era::taking(*current_hero, point, human_player);
    if (!visit.preparePile(current_hero, cell, true))
        return;
    if (taken) {
        manager.EraseAndFizzle(cell, point, advManager::FIZZLE_SOUND_PICKUP);
        return;
    }
    if (!visit.refresh(current_hero, cell))
        return;
    i32 amount = Era::takeMithril(current_hero, cell);
    if (!amount) {
        amount = Era::pileSize(cell);
        if (cell->objectIndex == GOLD)
            amount *= GOLD_PER_PILE_UNIT;
        current_hero->GiveResource(cell->objectIndex, amount);
    }
    if (human_player)
        resourceNotice(manager, cell->objectIndex, amount);
    manager.EraseAndFizzle(cell, point, advManager::FIZZLE_SOUND_PICKUP);
}

void advManager::DoCustomResource(NewmapCell* cell, hero* current_hero,
                                  type_point point, bool human_player, Era::AdventureVisit& visit)
{
    TreasureData* treasure = get_treasure_data(cell);
    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        // Retail bug: without a custom message the fight starts at once. A
        // guarded artifact names its guards and asks first.
        if (human_player) {
            if (!treasure->Message.empty()) {
                OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
                UpdBottomView(false, true, true);
                NormalDialog(treasure->Message.shown(MAP_TEXT_MESSAGE, point), NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
                    return;
                }
                if (!visit.refresh(current_hero, cell))
                    return;
                treasure = get_treasure_data(cell);
            }
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (DoCombat(point, current_hero, &current_hero->heroArmy,
                     NO_PLAYER, NULL, NULL, &treasure->Guardians))
            return;
        if (!visit.resume(current_hero, cell))
            return;
        current_hero->CheckLevel();
    } else if (human_player) {
        if (!treasure->Message.empty())
            NormalDialog(treasure->Message.shown(MAP_TEXT_MESSAGE, point), NORMAL_DIALOG_DEFAULT);
        // Complete displays the original amount before crediting an
        // unguarded custom pile. ERA must first calculate the bonus.
        if (!Era::plugins()) {
            i32 amount = cell->custom_resource_info.qty;
            if (cell->objectIndex == GOLD)
                amount *= GOLD_PER_PILE_UNIT;
            resourceNotice(*this, cell->objectIndex, amount);
            current_hero->GiveResource(cell->objectIndex, amount);
            EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
            return;
        }
    }
    receiveResource(*this, cell, current_hero, point, human_player, visit);
}

void advManager::DoEventResource(NewmapCell* cell, hero* current_hero,
                                 type_point point, bool human_player, Era::AdventureVisit& visit)
{
    if (cell->IsCustomized() && (!Era::cachedMithril(cell) || !Era::plainPickup(*cell))) {
        DoCustomResource(cell, current_hero, point, human_player, visit);
        return;
    }
    receiveResource(*this, cell, current_hero, point, human_player, visit);
}

// Show the icon for the mastery reached after GiveSS. If the hero cannot
// learn the skill or spell, the scholar teaches a primary skill instead.
void advManager::DoEventScholar(hero* current_hero, NewmapCell* cell,
                                type_point point, bool human_player)
{
    ScholarAwards award = cell->GetScholarAward();
    if (award == const_scholar_spell) {
        SpellID spell = cell->GetScholarSpell();
        if (current_hero->is_in_spellbook(spell)
            || akSpellTraits[spell].m_level
                   > current_hero->SSLevel[eSecSkillWisdom]
                       + MAX_SPELL_LEVEL_WITHOUT_WISDOM
            || !current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
            award = const_scholar_primary_skill;
        } else {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                             NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                             RES_SPELL, spell);
            current_hero->AddSpell(spell);
        }
    }
    if (award == const_scholar_secondary_skill) {
        TSecondarySkill skill = cell->GetScholarSecondarySkill();
        if (!current_hero->GiveSS(skill, 1)) {
            award = const_scholar_primary_skill;
        } else {
            if (human_player)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                    Era::plugins() ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,
                    DIALOG_CENTER, DIALOG_CENTER,
                    RES_SECONDARY_SKILL, (skill + 1) * kNumMasteries
                        + current_hero->SSLevel[skill] - 1);
            // ERA takes a declined skill back. The scholar leaves anyway.
            if (Era::plugins() && human_player
                && gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT) {
                if (current_hero->SSLevel[skill] == eMasteryBasic) {
                    --current_hero->numSSs;
                    current_hero->SSOrder[skill] = 0;
                }
                --current_hero->SSLevel[skill];
            }
        }
    }

    if (award == const_scholar_primary_skill) {
        TPrimarySkill primary = cell->GetScholarPrimarySkill();
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SCHOLAR],
                         NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         primary + RES_PRIMARY_SKILL_ATTACK, 1);
        current_hero->AdjustPrimarySkill(primary, 1);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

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
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_ARTIFACT, artifact.type, RES_SMALL_GOLD, 1000);
        }
        current_hero->GiveArtifact(artifact);
        current_hero->GiveResource(GOLD, 1000);
        if (!human_player)
            AI_equip_artifacts(current_hero);
        break;
    case const_sea_chest_gold:
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_GOLD], GOLD, 1500);
        current_hero->GiveResource(GOLD, 1500);
        break;
    case const_sea_chest_nothing:
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_SEA_CHEST_EMPTY]);
        break;
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// Redundant.
// The artifact's spell set again to none after its constructor did.
void advManager::DoEventSurvivor(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player)
{
    if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_SHIPWRECK_SURVIVOR_ARTIFACT_FORMAT],
                    akArtifactTraits[cell->extraInfo].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_ARTIFACT, cell->extraInfo);
        }
        type_artifact artifact;
        artifact.type = TArtifact(cell->extraInfo);
        artifact.spell = eSpellNone;
        current_hero->GiveArtifact(artifact);
        if (!human_player)
            AI_equip_artifacts(current_hero);
    } else {
        if (human_player)
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_SHIPWRECK_SURVIVOR_BACKPACK_FULL],
                NORMAL_DIALOG_DEFAULT);
    }

    EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
}

// A hero with a full backpack receives gold instead of the artifact.
void advManager::DoEventSkeleton(hero* current_hero, NewmapCell* cell,
                                 bool human_player)
{
    if (cell->SkeletonHasTreasure()) {
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact(cell->GetSkeletonArtifact());
            if (human_player) {
                // Buka's text is a whole sentence with the name inside it.
                const char* found =
                    (*AdventureEventText)[ADV_EVENT_TEXT_SKELETON_ARTIFACT_PREFIX];
                if (strstr(found, "%s"))
                    sprintf(gText, found, akArtifactTraits[artifact.type].m_name);
                else
                    sprintf(gText, "%s %s", found, akArtifactTraits[artifact.type].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                             RES_ARTIFACT, artifact.type);
            }
            current_hero->GiveArtifact(artifact);
            if (!human_player)
                AI_equip_artifacts(current_hero);
        } else {
            if (human_player) {
                sprintf(gText,
                        "%s.",
                        (*GameText)[GENERAL_TEXT_TREASURE_CAPTION]);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                             GOLD, 1000);
            }
            current_hero->GiveResource(GOLD, 1000);
        }
        cell->SetSkeleton(cell->GetItemId(), false, eArtifactNone);
    } else {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_SKELETON_EMPTY]);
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
        result = format_string("%s'%s'.", prompt, akSpellTraits[spell].m_name);

    gpGame->SetInfoFlag(type, giCurPlayer);
    cell->SetCellVisited(current_hero->playerOwner);

    if (current_hero->is_in_spellbook(spell)) {
        if (!human_player)
            return;
        result += (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_SPELL_KNOWN_SUFFIX];
        const TObjectPanelMessage panel =
            refusal_panel(result.c_str(), RES_SPELL, spell);
        ObjectMessage(result.c_str(), const_no_resource, 0,
                      const_no_resource, 0, &panel);
        return;
    }

    if (!current_hero->IsWieldingArtifact(eArtifactSpellbook)) {
        if (human_player) {
            result += (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_NO_SPELLBOOK_SUFFIX];
            const TObjectPanelMessage panel =
                refusal_panel(result.c_str(), RES_SPELL, spell);
            ObjectMessage(result.c_str(), const_no_resource, 0,
                          const_no_resource, 0, &panel);
        }
        return;
    }

    if (akSpellTraits[spell].m_level
        > current_hero->SSLevel[eSecSkillWisdom]
            + MAX_SPELL_LEVEL_WITHOUT_WISDOM) {
        if (human_player) {
            result += (*AdventureEventText)[ADV_EVENT_TEXT_SHRINE_NO_WISDOM_SUFFIX];
            const TObjectPanelMessage panel =
                refusal_panel(result.c_str(), RES_SPELL, spell);
            ObjectMessage(result.c_str(), const_no_resource, 0,
                          const_no_resource, 0, &panel);
        }
        return;
    }

    if (human_player)
        ObjectMessage(result.c_str(), RES_SPELL, spell);
    current_hero->AddSpell(spell);
}

i32 AI_VisitSirens(const hero* current_hero, armyGroup& army);

void advManager::DoEventSiren(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    if (current_hero->flags & hero::HERO_FLAG_VISITED_SIRENS) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_SIRENS_VISITED]);
        return;
    }

    i32 experience = AI_VisitSirens(current_hero, current_hero->heroArmy);
    if (experience) {
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_SIRENS_EXPERIENCE_FORMAT],
                    experience);
            ObjectMessage(gText);
        }
        current_hero->GiveExperience(experience);
    } else {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_SIRENS_NO_LOSS],
                         NORMAL_DIALOG_DEFAULT);
    }
    current_hero->flags |= hero::HERO_FLAG_VISITED_SIRENS;
}

void advManager::DoCustomSpellScroll(hero* current_hero, NewmapCell* cell,
                                     type_point point, bool human_player)
{
    TreasureData* treasure = get_treasure_data(cell);
    SpellID spell = SpellID(cell->custom_spell_scroll_info.spell);
    type_artifact artifact(spell);

    if (treasure->HasCustomGuardians && treasure->Guardians.GetNumArmies()) {
        if (human_player) {
            if (!treasure->Message.empty()) {
                NormalDialog(treasure->Message.shown(MAP_TEXT_MESSAGE, point), NORMAL_DIALOG_YESNO);
                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT)
                    return;
            }
        } else if (AI_value_of_event(current_hero, point) <= 0) {
            return;
        }

        if (!DoCombat(point, current_hero, &current_hero->heroArmy,
                      NO_PLAYER, NULL, NULL, &treasure->Guardians)) {
            current_hero->CheckLevel();
            if (human_player) {
                sprintf(gText,
                        (*AdventureEventText)[ADV_EVENT_TEXT_GUARDED_REWARD_FORMAT],
                        akSpellTraits[spell].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                             RES_SPELL, spell);
            }
            current_hero->GiveArtifact(artifact);
            if (!human_player)
                AI_equip_artifacts(current_hero);
            EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        }
        return;
    }

    if (human_player) {
        if (!treasure->Message.empty()) {
            NormalDialog(treasure->Message.shown(MAP_TEXT_MESSAGE, point), NORMAL_DIALOG_DEFAULT,
                         DIALOG_CENTER, DIALOG_CENTER, RES_SPELL, spell);
        } else {
            std::string text;
            text = format_string((*AdventureEventText)[ADV_EVENT_TEXT_SPELL_SCROLL_FORMAT],
                                 akSpellTraits[spell].m_name);
            NormalDialog(text.c_str(), NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER, RES_SPELL, spell);
        }
    }
    current_hero->GiveArtifact(artifact);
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
                         NORMAL_DIALOG_DEFAULT);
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
        const TObjectPanelMessage panel(TObjectPanelMessage::LAYOUT_ICONS,
            format_string("{%s}", gQuickViewText[SPELL_SCROLL]).c_str(),
            RES_SPELL, spell);
        ObjectMessage(gText, RES_SPELL, spell, const_no_resource, 0, &panel);
    }
    current_hero->GiveArtifact(scroll);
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
            advWindow->UpdateHeroLocators();
        granted |= STABLES_MOVEMENT;
    }
    if (current_hero->CreatureTypeCount(eCreatureCavalier)) {
        current_hero->UpgradeCreatures(eCreatureCavalier, eCreatureChampion);
        granted |= STABLES_UPGRADE;
    }

    if (human_player) {
        switch (granted) {
        case STABLES_NOTHING:
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_STABLES_NOTHING]);
            break;
        case STABLES_MOVEMENT:
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_STABLES_MOVEMENT]);
            break;
        case STABLES_UPGRADE:
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_STABLES_UPGRADE],
                         NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_MONSTER, eCreatureChampion);
            break;
        case STABLES_MOVEMENT_AND_UPGRADE:
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_STABLES_BOTH],
                          RES_MONSTER, eCreatureChampion);
            break;
        }
    }
}

void advManager::DoEventTemple(hero* current_hero, NewmapCell* cell,
                               bool human_player)
{
    if ((current_hero->flags & hero::HERO_FLAG_VISITED_TEMPLE)
        || (current_hero->flags & hero::HERO_FLAG_TEMPLE_SUNDAY)) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_TEMPLE_VISITED]);
    } else {
        gpGame->SetInfoFlag(TempleInfo, giCurPlayer);
        if (gpGame->day == DAY_OF_WEEK_SUNDAY) {
            current_hero->flags |= hero::HERO_FLAG_TEMPLE_SUNDAY;
            current_hero->moraleBonus += 2;
            if (human_player)
                ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_TEMPLE],
                              RES_GOOD_MORALE, 0, RES_GOOD_MORALE, 0);
        } else {
            current_hero->flags |= hero::HERO_FLAG_VISITED_TEMPLE;
            current_hero->moraleBonus++;
            if (human_player)
                ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_TEMPLE],
                              RES_GOOD_MORALE, 0);
        }
    }
}

void advManager::DoEventTrainingGrounds(hero* current_hero, NewmapCell* cell,
                                        type_point point, bool human_player)
{
    const u32 stone = 1U << cell->GetItemId();
    if (current_hero->TrainingGroundFlags & stone) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_TRAINING_GROUNDS_VISITED]);
        return;
    }

    i32 amount = static_cast<i32>(current_hero->GetExperienceBonusFactor()
                                  * Era::adventureExperience(*current_hero, *cell, point));
    if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_TRAINING_GROUNDS],
                      RES_EXPERIENCE, amount);
    current_hero->GiveExperience(amount, DEFER_LEVEL_CHECK);
    current_hero->TrainingGroundFlags |= stone;
    gpGame->SetInfoFlag(TrainingGroundsInfo, giCurPlayer);
    current_hero->CheckLevel();
}

bool AI_choose_resource_or_experience(const hero* current_hero,
                                      EGameResource resource,
                                      i32 amount, i32 experience);

void advManager::DoTreasureDialog(hero* current_hero, i32 amount,
                                  bool human_player)
{
    bool takeGold;
    i32 experience = static_cast<i32>(static_cast<float>(amount - 500)
                                      * current_hero->GetExperienceBonusFactor());

    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_TREASURE_GOLD_OR_EXPERIENCE],
                     NORMAL_DIALOG_CHOOSE, DIALOG_CENTER, DIALOG_CENTER,
                     GOLD, amount, RES_EXPERIENCE, experience, NORMAL_DIALOG_SHOW_OR_TEXT);
        takeGold = gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT
            || gpWindowManager->dialogReturn == DIALOG_RETURN_CHOICE_1;
    } else {
        takeGold = AI_choose_resource_or_experience(current_hero, GOLD, amount,
                                                experience);
    }

    if (takeGold)
        current_hero->GiveResource(GOLD, amount);
    else
        current_hero->GiveExperience(experience, DEFER_LEVEL_CHECK);
}

// Opening a chest can give enough experience for a level. Finish the
// pickup animation before offering the level choices.
void advManager::DoEventTreasure(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool human_player, Era::AdventureVisit& visit)
{
    if (cell->TreasureIsArtifact()) {
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact(cell->GetTreasureArtifact());
            if (human_player) {
                sprintf(gText,
                        (*AdventureEventText)[ADV_EVENT_TEXT_TREASURE_ARTIFACT_FORMAT],
                        akArtifactTraits[artifact.type].m_name);
                NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                             RES_ARTIFACT, artifact.type);
            }
            current_hero->GiveArtifact(artifact);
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
void advManager::DoEventTreeOfKnowledge(hero* current_hero,
                                        NewmapCell* cell,
                                        bool human_player)
{
    i16 itemId = cell->GetItemId();
    if (current_hero->TreeOfKnowledgeFlags & (1 << itemId)) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_VISITED]);
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    gpGame->SetInfoFlag(TreeOfKnowledgeInfo, giCurPlayer);
    i32 experience = current_hero->GetExperienceIncrement();

    switch (cell->GetTreePrice()) {
    case const_tree_wants_nothing:
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_FREE],
                          RES_EXPERIENCE, DIALOG_ONE_LEVEL);
        break;
    case const_tree_wants_gold:
        if (gpCurPlayer->resources[GOLD] < TREE_OF_KNOWLEDGE_GOLD_COST) {
            if (human_player)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_NO_GOLD],
                    NORMAL_DIALOG_DEFAULT);
            return;
        }
        if (human_player) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_GOLD_PROMPT],
                NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER,
                RES_EXPERIENCE, DIALOG_ONE_LEVEL);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                return;
        } else if (AI_choose_resource_or_experience(
                       current_hero, GOLD, TREE_OF_KNOWLEDGE_GOLD_COST,
                       experience)) {
            return;
        }
        gpCurPlayer->resources[GOLD] -= TREE_OF_KNOWLEDGE_GOLD_COST;
        break;
    case const_tree_wants_gems:
        if (gpCurPlayer->resources[GEMS] < TREE_OF_KNOWLEDGE_GEM_COST) {
            if (human_player)
                NormalDialog(
                    (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_NO_GEMS],
                    NORMAL_DIALOG_DEFAULT);
            return;
        }
        if (human_player) {
            NormalDialog(
                (*AdventureEventText)[ADV_EVENT_TEXT_TREE_OF_KNOWLEDGE_GEMS_PROMPT],
                NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER,
                RES_EXPERIENCE, DIALOG_ONE_LEVEL);
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
                return;
        } else if (AI_choose_resource_or_experience(
                       current_hero, GEMS, TREE_OF_KNOWLEDGE_GEM_COST,
                       experience)) {
            return;
        }
        gpCurPlayer->resources[GEMS] -= TREE_OF_KNOWLEDGE_GEM_COST;
        break;
    case const_tree_price_count:
        // No price is deducted for the count sentinel.
        break;
    }

    current_hero->GiveExperience(experience, DEFER_LEVEL_CHECK);
    current_hero->TreeOfKnowledgeFlags |= 1 << itemId;
    current_hero->CheckLevel();
}

void advManager::DoEventWagon(hero* current_hero, NewmapCell* cell,
                              bool human_player)
{
    cell->SetCellVisited(current_hero->playerOwner);
    if (!cell->WagonIsFull()) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_WAGON_EMPTY]);
        return;
    }

    if (cell->WagonHasArtifact()
        && current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
        type_artifact artifact(cell->GetWagonArtifact());
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_WAGON_ARTIFACT_FORMAT],
                    akArtifactTraits[artifact.type].m_name);
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_ARTIFACT, artifact.type);
        }
        current_hero->GiveArtifact(artifact);
        if (!human_player)
            AI_equip_artifacts(current_hero);
    } else {
        EGameResource resource = cell->GetWagonResource();
        i16 amount = cell->GetWagonAmount();
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_WAGON_RESOURCE],
                          resource, amount);
        current_hero->GiveResource(resource, amount);
    }
    cell->EmptyWagon();
}

void advManager::monsters_give_reward(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (!cell->IsCustomized())
        return;

    MonsterData* reward = &map->CustomMonsterList[cell->monster_info.index];
    if (reward->Artifact != eArtifactNone) {
        if (current_hero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY) {
            if (human_player)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_BACKPACK_FULL],
                             NORMAL_DIALOG_DEFAULT);
        } else {
            if (human_player)
                NormalDialog("", NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                             RES_ARTIFACT, reward->Artifact);
            current_hero->GiveArtifact(type_artifact(reward->Artifact));
            if (!human_player)
                AI_equip_artifacts(current_hero);
        }
    }

    for (i16 resource = 0; resource < NUM_RESOURCES; resource++) {
        if (reward->ResQty[resource]) {
            if (human_player)
                NormalDialog("", NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                             resource, reward->ResQty[resource]);
            current_hero->GiveResource(resource, reward->ResQty[resource]);
        }
    }
}

void advManager::monsters_fight(hero* current_hero, NewmapCell* cell,
                               type_point point, bool human_player)
{
    TCreatureType type;
    type = cell->GetCreatureType();
    i32 amount = cell->monster_info.qty;
    i32 winner = CombatMonsterEvent(current_hero, type, &amount,
                                    cell, point,
                                    eCreatureNone, 0, 0,
                                    eCreatureNone, 0, 0, true);
    cell->monster_info.qty = amount;

    // Retail bug: if both sides destroy each other, no one wins but the
    // monsters still leave the map. When they were the goal of the map, it
    // can no longer be won by defeating them.
    if (winner == COMBAT_WINNER_LEFT) {
        Era::bandGone(Era::BandEndBeaten, point);
        monsters_give_reward(current_hero, cell, human_player);
        if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                current_hero, point)) {
            CheckEndGame(END_GAME_FORCE_NONE);
        }
    }

    if (amount == 0) {
        EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    }
}

bool AI_bribe_monsters(const hero* current_hero, NewmapCell* cell,
                       armyGroup& monsters, i32 gold_cost);
void do_monster_join_dialog(hero* inHero, TCreatureType type, i32 amount);

// Letting a stack flee counts as defeating it for the map objective.
void advManager::monsters_flee(hero* current_hero, NewmapCell* cell,
                              type_point point, bool human_player)
{
    TCreatureType type;
    type = cell->GetCreatureType();

    if (human_player) {
        sprintf(gText,
                (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_FLEE_FORMAT],
                GetArmyName(type));
        NormalDialog(gText, NORMAL_DIALOG_YESNO);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            monsters_fight(current_hero, cell, point, human_player);
            return;
        }
    } else if (AI_value_of_event(current_hero, point) > 0) {
        monsters_fight(current_hero, cell, point, human_player);
        return;
    }

    Era::bandGone(Era::BandEndFled, point);
    gpGame->worldMap.monster_defeated(point, current_hero->playerOwner);
    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
            current_hero, point))
        CheckEndGame(END_GAME_FORCE_NONE);
}

// Enlist the same creatures the hero would fight. Full armies can
// choose which stacks to take, just as when opening a Pandora's Box.
static void receiveBand(hero* h, armyGroup& band, bool human)
{
    if (h->heroArmy.Merge(&band))
        return;
    if (human) {
        do_monster_join_dialog(h, band, false);
        return;
    }
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const TCreatureType type = band.armies[i];
        const i32 count = band.numTroops[i];
        if (type == eCreatureNone || count <= 0 || h->heroArmy.Add(type, count))
            continue;
        // The AI purchaser accepts one signed short per offer.
        const i32 first = min(SHRT_MAX, count);
        AI_join_decision(h, type, i16(first));
        if (count > first && h->heroArmy.IsMember(type))
            h->heroArmy.Add(type, count - first);
    }
}

static std::string bandOffer(const armyGroup& band, i32 price)
{
    std::string message = price ? format_string("Hire this band for %d gold?", price) :
                                  std::string("These troops wish to join you. Accept?");
    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i)
        if (band.numTroops[i] > 0)
            message += format_string("\n%d %s", band.numTroops[i], GetArmyName(band.armies[i], band.numTroops[i]));
    return message;
}

// Once the hero accepts, resolve any lack of army space before giving
// the reward. Even a stack that does not fit leaves the map.
bool advManager::monsters_join(hero* current_hero, NewmapCell* cell,
                              type_point point, bool want_to_fight,
                              bool human_player)
{
    TCreatureType iMonType;
    iMonType = cell->GetCreatureType();
    i32 numMons = cell->monster_info.qty;
    armyGroup band;
    const bool saved = Era::bandRoster(*cell, point, band);

    if (human_player) {
        if (saved) {
            NormalDialog(bandOffer(band, 0).c_str(), NORMAL_DIALOG_YESNO);
        } else {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_JOIN_FORMAT],
                    GetArmyName(iMonType));
            NormalDialog(gText, NORMAL_DIALOG_YESNO);
        }
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            if (human_player && want_to_fight)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_INSULTED],
                             NORMAL_DIALOG_DEFAULT);
            return false;
        }
    }

    gpGame->worldMap.monster_defeated(point, current_hero->playerOwner);
    if (saved)
        receiveBand(current_hero, band, human_player);
    else if (!current_hero->heroArmy.Add(iMonType, numMons)) {
        if (human_player)
            do_monster_join_dialog(current_hero, iMonType, numMons);
        else
            AI_join_decision(current_hero, iMonType, numMons);
    }

    Era::bandGone(Era::BandEndJoined, point);
    monsters_give_reward(current_hero, cell, human_player);
    if (human_player)
        UpdBottomView(true, true, true);

    EraseAndFizzle(cell, point, FIZZLE_SOUND_KILL_FADE);
    return true;
}

// The plural prompt consists of two text rows. Only the second takes
// the number of creatures, their name and the total price.
bool advManager::monsters_sell_out(hero* current_hero, NewmapCell* cell,
                                 type_point point, bool want_to_fight,
                                 bool human_player)
{
    TCreatureType iMonType;
    iMonType = cell->GetCreatureType();
    i32 numMons = cell->monster_info.qty;
    armyGroup band;
    const bool saved = Era::bandRoster(*cell, point, band);
    i32 cost = saved ? Era::bandValue(band, true) : akCreatureTypeTraits[iMonType].cost[GOLD] * numMons;

    if (cost > gpGame->player[current_hero->playerOwner].resources[GOLD])
        return false;

    if (!human_player) {
        armyGroup offer(iMonType, numMons);
        if (saved)
            offer = band;
        if (!AI_bribe_monsters(current_hero, cell, offer, cost))
            return false;
    } else {
        if (saved) {
            NormalDialog(bandOffer(band, cost).c_str(), NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER, GOLD, cost);
        } else if (numMons == 1) {
            sprintf(gText,
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_ONE_FORMAT],
                    GetArmyName(iMonType, CREATURE_NAME_SINGULAR), cost);
        } else {
            char cTemp[300];
            strcpy(gText, (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_PREFIX]);
            sprintf(cTemp,
                    (*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_SELL_OUT_MANY_FORMAT],
                    numMons, GetArmyName(iMonType), cost);
            strcat(gText, cTemp);
        }
        if (!saved)
            NormalDialog(gText, NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER, GOLD, cost);
        if (gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE) {
            if (human_player && want_to_fight)
                NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_MONSTERS_INSULTED],
                             NORMAL_DIALOG_DEFAULT);
            return false;
        }
    }

    gpGame->worldMap.monster_defeated(point, current_hero->playerOwner);
    gpGame->player[current_hero->playerOwner].resources[GOLD] -= cost;
    if (saved)
        receiveBand(current_hero, band, human_player);
    else if (!current_hero->heroArmy.Add(iMonType, numMons)) {
        if (human_player)
            do_monster_join_dialog(current_hero, iMonType, numMons);
        else
            AI_join_decision(current_hero, iMonType, numMons);
    }

    Era::bandGone(Era::BandEndJoined, point);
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
i32 advManager::get_like_modifier(hero* current_hero, TCreatureType creature)
{
    i32 kinCount = 0;
    i32 armyCount = 0;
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

    for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; i++) {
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

i32 advManager::get_force_modifier(float strength_ratio)
{
    if (strength_ratio >= 7.0)
        return 11;
    if (strength_ratio >= 1.0)
        return static_cast<i32>(strength_ratio * 2 - 2);
    if (strength_ratio > 0.5)
        return -1;
    if (strength_ratio > 0.333)
        return -2;
    return -3;
}

// On Easy a human hero gets one extra level of Diplomacy, up to Expert.
void advManager::DoWanderingMonsterResult(NewmapCell* cell,
                                          hero* current_hero, type_point point,
                                          bool human_player)
{
    TCreatureType iMonType;
    iMonType = cell->GetCreatureType();
    i32 iNumTroops = cell->monster_info.qty;
    float strengthRatio;
    cell->monster_info.never_flee = Era::standsGround(*cell, point);
    const bool mayJoin = Era::acceptsFollowers(current_hero, human_player);
    const bool freeJoin = mayJoin && Era::joinsFree(*cell, point, current_hero);
    i32 creature_join_value = cell->monster_info.disposition;
    i32 heroStrength;
    i32 monsterStrength;
    i16 like_modifier;
    i16 diplomacy;
    i16 forceModifier;
    bool wantToFight = true;

    if (cell->IsCustomized()) {
        MonsterData* customMonster =
            &map->CustomMonsterList[cell->monster_info.index];
        if (human_player && !customMonster->Message.empty())
            NormalDialog(customMonster->Message.shown(MAP_TEXT_MESSAGE, point), NORMAL_DIALOG_DEFAULT);
    }

    heroStrength = AI_approximate_strength(current_hero);
    diplomacy = Era::diplomacy(*current_hero);
    armyGroup band;
    monsterStrength = Era::bandRoster(*cell, point, band) ? max(1, Era::bandValue(band, false)) :
                      iNumTroops * akCreatureTypeTraits[iMonType].AI_value;
    strengthRatio = static_cast<float>(heroStrength) / monsterStrength;
    like_modifier = get_like_modifier(current_hero, iMonType);
    forceModifier = get_force_modifier(strengthRatio);

    if (gpGame->sSetup.difficulty == GAME_DIFFICULTY_EASY && human_player)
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
    if (creature_join_value <= diplomacy + like_modifier + 1 && freeJoin) {
        if (monsters_join(current_hero, cell, point, wantToFight,
                          human_player)) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                    current_hero, point))
                CheckEndGame(END_GAME_FORCE_NONE);
            return;
        }
    } else if (mayJoin && creature_join_value <= diplomacy * 2 + like_modifier + 1) {
        if (monsters_sell_out(current_hero, cell, point, wantToFight,
                              human_player)) {
            if (gpGame->sMapHeader.m_victoryCondition.CheckForDefeatedMonsterWin(
                    current_hero, point))
                CheckEndGame(END_GAME_FORCE_NONE);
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
    UpdateScreen();
    DoWanderingMonsterResult(cell, current_hero, point, human_player);
    monAttackObjIndex = -1;
    monAttackSpriteIndex = -1;
}

// The AI values the lesson against one level's experience and trains
// the weaker skill, choosing Attack in a tie. Canceling costs nothing.
void advManager::DoEventWarSchool(hero* current_hero, NewmapCell* cell,
                                  bool human_player)
{
    if (current_hero->WarSchoolFlags & (1 << cell->extraInfo)) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_VISITED],
                         NORMAL_DIALOG_DEFAULT);
        return;
    }

    gpGame->SetInfoFlag(WarSchoolInfo, giCurPlayer);
    if (gpCurPlayer->resources[GOLD] < SCHOOL_TUITION_GOLD) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_NO_GOLD],
                         NORMAL_DIALOG_DEFAULT);
        return;
    }

    TPrimarySkill skill = ePriSkillAttack;
    if (human_player) {
        OverrideBottomView(BVTYPE_NONE, BOTTOM_VIEW_DEFAULT_TIME);
        UpdBottomView(false, true, true);
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WAR_SCHOOL_CHOOSE],
                     NORMAL_DIALOG_CHOOSE_OPTIONAL, DIALOG_CENTER, DIALOG_CENTER,
                     RES_PRIMARY_SKILL_ATTACK, 1, RES_PRIMARY_SKILL_DEFENSE, 1);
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
        i32 experience = current_hero->GetExperienceIncrement();
        if (AI_choose_resource_or_experience(
                current_hero, GOLD, SCHOOL_TUITION_GOLD, experience))
            return;
        if (current_hero->GetPrimarySkill(skill)
            > current_hero->GetPrimarySkill(ePriSkillDefense))
            skill = ePriSkillDefense;
    }

    current_hero->AdjustPrimarySkill(skill, 1);
    current_hero->WarSchoolFlags |= 1 << cell->extraInfo;
    gpCurPlayer->resources[GOLD] -= SCHOOL_TUITION_GOLD;
}

// The AI skips a tomb its team has opened or a reward it cannot carry.
void advManager::do_event_warrior_tomb(hero* current_hero, NewmapCell* cell,
                                    bool human_player)
{
    if (human_player) {
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_PROMPT],
                     NORMAL_DIALOG_YESNO);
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
            NormalDialog(gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                         RES_ARTIFACT, artifact.type);
        }
        current_hero->GiveArtifact(artifact);
        if (!human_player)
            AI_equip_artifacts(current_hero);
        cell->empty_tomb();
    } else if (human_player && ObjectMessagesInPanel()) {
        // One picture of the whole loss, morale -3, for the dialog's
        // three bad morale icons.
        TObjectPanelMessage panel(TObjectPanelMessage::LAYOUT_ICONS,
            format_string("{%s}", gQuickViewText[WARRIOR_TOMB]).c_str(),
            RES_BAD_MORALE, 0);
        panel.icons[0].m_spriteFrameIndex = MORALE_LUCK_NEUTRAL_FRAME - MORALE_LUCK_LIMIT;
        ShowObjectPanel(panel);
    } else if (human_player) {
        NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WARRIOR_TOMB_EMPTY],
                     NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                     RES_BAD_MORALE, 0, RES_BAD_MORALE, 0,
                     NORMAL_DIALOG_NO_SPECIAL, 0, RES_BAD_MORALE, 0);
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (!(current_hero->flags & hero::HERO_FLAG_VISITED_WARRIOR_TOMB)) {
        current_hero->flags |= hero::HERO_FLAG_VISITED_WARRIOR_TOMB;
        current_hero->moraleBonus -= 3;
    }
}

void advManager::do_event_water_wheel(hero* current_hero, NewmapCell* cell,
                                   bool human_player)
{
    i32 gold = cell->get_wheel_gold();

    cell->SetCellVisited(current_hero->playerOwner);
    if (gold == 0) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_WATER_WHEEL_EMPTY]);
    } else {
        if (human_player) {
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_WATER_WHEEL_GOLD], GOLD, gold);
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
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_WATERING_HOLE_VISITED]);
        return;
    }
    if (human_player)
        ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_WATERING_HOLE], RES_GOOD_MORALE, 0);
    gpGame->SetInfoFlag(WateringHoleInfo, giCurPlayer);
    current_hero->flags |= hero::HERO_FLAG_VISITED_WATERING_HOLE;
    current_hero->moraleBonus++;
    current_hero->maxMobility += WATERING_HOLE_MOVEMENT;
    current_hero->currMobility += WATERING_HOLE_MOVEMENT;
    if (human_player)
        advWindow->UpdateHeroLocators();
}

void advManager::do_event_windmill(hero* current_hero, NewmapCell* cell,
                                 bool human_player)
{
    i16 amount = cell->get_windmill_amount();
    EGameResource resource = cell->get_windmill_resource();

    cell->SetCellVisited(current_hero->playerOwner);
    if (amount == 0) {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_WINDMILL_EMPTY]);
    } else {
        if (human_player)
            ObjectMessage((*AdventureEventText)[ADV_EVENT_TEXT_WINDMILL_RESOURCE],
                          resource, amount);
        current_hero->GiveResource(resource, amount);
        cell->set_windmill(resource, 0);
    }
}

void advManager::do_event_witch_hut(hero* current_hero, NewmapCell* cell,
                                 bool human_player)
{
    TSecondarySkill skill = cell->get_witch_skill();

    cell->SetCellVisited(current_hero->playerOwner);
    gpGame->SetInfoFlag(WitchHutInfo, giCurPlayer);
    if (skill == eSecSkillNone) {
        if (human_player)
            NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WITCH_HUT_NO_SKILL],
                         NORMAL_DIALOG_DEFAULT);
        return;
    }
    if (current_hero->SSLevel[skill]) {
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[
                        ADV_EVENT_TEXT_WITCH_HUT_KNOWN_FORMAT],
                    akSSkillTraits[skill].m_name);
            const TObjectPanelMessage panel = refusal_panel(gText,
                RES_SECONDARY_SKILL, (skill + 1) * kNumMasteries);
            ObjectMessage(gText, const_no_resource, 0, const_no_resource, 0,
                          &panel);
        }
        return;
    }
    if (current_hero->numSSs >= Era::maxSkills()) {
        if (human_player) {
            sprintf(gText,
                    (*AdventureEventText)[
                        ADV_EVENT_TEXT_WITCH_HUT_FULL_FORMAT],
                    akSSkillTraits[skill].m_name);
            const TObjectPanelMessage panel = refusal_panel(gText,
                RES_SECONDARY_SKILL, (skill + 1) * kNumMasteries);
            ObjectMessage(gText, const_no_resource, 0, const_no_resource, 0,
                          &panel);
        }
        return;
    }
    if (human_player) {
        sprintf(gText,
                (*AdventureEventText)[
                    ADV_EVENT_TEXT_WITCH_HUT_LEARN_FORMAT],
                akSSkillTraits[skill].m_name);
    }
    Era::offerHutLesson(current_hero, skill, human_player ? gText : NULL);
}

void Era::offerHutLesson(hero* who, i32 skill, const char* prompt)
{
    if (prompt) {
        // Skip the first three frames. The basic icon comes first for each skill.
        NormalDialog(prompt, plugins() ? NORMAL_DIALOG_YESNO : NORMAL_DIALOG_DEFAULT,
                     DIALOG_CENTER, DIALOG_CENTER,
                     RES_SECONDARY_SKILL, (skill + 1) * kNumMasteries);
        if (plugins() && gpWindowManager->dialogReturn == DIALOG_RETURN_DECLINE)
            return;
    }
    who->GiveSS(skill, 1);
}

void advManager::do_event_lith_one_way(hero* current_hero, NewmapCell* cell,
                                   type_point point, bool human_player)
{
    type_point exit_point;
    if (!gpGame->get_random_lith_exit(cell, current_hero->get_location().z, exit_point))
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

    if (!Era::crossing(*current_hero, point, exit_point, human_player))
        return;
    StopCursor(true);
    TeleportTo(current_hero, exit_point,
               "telptout.wav",
               false, true, false);
}

void advManager::do_event_lith_two_way(hero* current_hero, NewmapCell* cell,
                                   type_point point, bool human_player)
{
    type_point exit_point;
    if (!gpGame->get_random_lith(cell, current_hero->get_location().z, exit_point))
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

    if (!Era::crossing(*current_hero, point, exit_point, human_player))
        return;
    StopCursor(true);
    gpAdvManager->TeleportTo(current_hero, exit_point, "telptout.wav", false, true, false);
}

void advManager::do_event_whirlpool(hero* current_hero,
                                    NewmapCell* cell,
                                    type_point point, bool human_player)
{
    type_point exit_point;
    if (!gpGame->get_random_whirlpool(cell->extraInfo, current_hero->get_location().z, exit_point))
        return;
    // Retail bug: an enemy hero may stand on the exit. Monoliths fight that
    // hero first. Here the two heroes end up on the same tile.
    if (!Era::crossing(*current_hero, point, exit_point, human_player))
        return;
    StopCursor(true);
    gpAdvManager->TeleportTo(current_hero, exit_point, NULL, false, true, false);
}

void advManager::meet(hero& who, type_point point)
{
    DispatchEvent(&who, GetCell(point), point, gpGame->IsHuman(who.playerOwner));
}

void advManager::DispatchEvent(hero* current_hero, NewmapCell* cell, type_point point, bool human_player)
{
    i32 event = cell->type;
    // Enter2Object calls CorrectDwellings before any visit script or curse can refuse entry.
    Era::changeMessengers(*cell, point);
    if (Era::barred(current_hero, cell, human_player))
        return;
    Era::AdventureVisit visit(*current_hero, *cell, point);
    MobilizeCurrHero(DURING_HERO_MOVE, false, false);
    const bool dwelling = event == CREATURE_GENERATOR_1 || event == CREATURE_GENERATOR_4 ||
        event == REFUGEE_CAMP;
    Era::Recruitment price(dwelling ? current_hero : NULL);

    if (Era::visiting(*current_hero, point, human_player)) {
        // What a rule did in the game's place was a visit as well.
        if (visit.resume(current_hero, cell, false))
            Era::visited(*current_hero, point, human_player);
        return;
    }
    // A rule may have fought with the hero and left the visit to the game.
    visit.resume(current_hero, cell);
    // An artifact and a pile come later, when nobody guards them any more.
    if (((event == TREASURE_CHEST && !cell->objectIndex) || event == CAMPFIRE) && visit.refresh(current_hero, cell) &&
        Era::taking(*current_hero, point, human_player)) {
        if (visit.refresh(current_hero, cell))
            EraseAndFizzle(cell, point, FIZZLE_SOUND_PICKUP);
        Era::visited(*current_hero, point, human_player);
        return;
    }
    if (visit.known() && visit.refresh(current_hero, cell)) switch (event) {
    case ALTAR_OF_SACRIFICE:
        if (!human_player)
            break;
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        {
            type_sacrifice_window sacrifice_window(
                current_hero, gpGame->GetLocalPlayerGamePos());
            sacrifice_window.CenterWindow();
            sacrifice_window.DoModal(false);
            Reseed();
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
        DoEventArtifact(current_hero, cell, point, human_player, visit);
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
    case CARTOGRAPHER: {
        const i32 mapPrice = 1000;
        if (!human_player)
            break;
        if (gpGame->cartographerFlags[cell->objectIndex]
            & giCurPlayerBit) {
            ObjectMessage((*AdventureEventText)[
                              ADV_EVENT_TEXT_CARTOGRAPHER_VISITED]);
        } else if (gpCurPlayer->resources[GOLD] < mapPrice) {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_CARTOGRAPHER_NO_GOLD],
                         NORMAL_DIALOG_DEFAULT);
        } else {
            switch (cell->objectIndex) {
            case CARTOGRAPHER_WATER:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_WATER],
                             NORMAL_DIALOG_YESNO);
                break;
            case CARTOGRAPHER_LAND:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_LAND],
                             NORMAL_DIALOG_YESNO);
                break;
            case CARTOGRAPHER_UNDERGROUND:
                NormalDialog((*AdventureEventText)[
                                 ADV_EVENT_TEXT_CARTOGRAPHER_UNDERGROUND],
                             NORMAL_DIALOG_YESNO);
                break;
            }
            if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
                gpCurPlayer->resources[GOLD] -= mapPrice;
                // Retail bug: the opened map is neither recorded nor sent.
                // A replay does not show it. An ally in a network game does
                // not see it until the next saved game arrives.
                gpGame->MakeTerrainVisible(
                    giCurPlayer,
                    gpGame->cartographerMask[cell->objectIndex]);
                gpGame->cartographerFlags[cell->objectIndex]
                    |= giCurPlayerBit;
                CompleteDraw(false);
                UpdateScreen();
            }
        }
        break;
    }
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
                     NORMAL_DIALOG_DEFAULT);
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
                i32 lost = DoCombat(point, current_hero, &current_hero->heroArmy,
                                    thisGarrison->playerOwner, NULL, NULL,
                                    ag);
                if (lost)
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
            hill_fort_window.CenterWindow();
            hill_fort_window.DoModal();
        }
        gpGame->SetInfoFlag(HillFortInfo, giCurPlayer);
        break;
    case HUT_OF_MAGI: {
        i32 x;
        i32 y;
        NewmapCell* eyeCell;
        if (human_player)
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_HUT_OF_MAGI],
                         NORMAL_DIALOG_DEFAULT);
        if (gbRemoteOn && pDPlay
            && giCurPlayer == gpGame->GetLocalPlayerGamePos()) {
            CNetMsgHandler* handler = pDPlay->GetNetMsgHandler();
            if (handler)
                handler->SetInPopup(false);
        }
        type_point old_origin = map_origin;
        DemobilizeCurrHero();
        for (i32 zEye = 0; zEye < gpGame->GetNumMapLevels(); zEye++) {
            for (x = 0; x < MAP_WIDTH; x++) {
                for (y = 0; y < MAP_HEIGHT; y++) {
                    eyeCell = gpGame->worldMap.cell(x, y, zEye);
                    if (eyeCell->type == EYE_OF_MAGI
                        && eyeCell->is_trigger) {
                        // Retail bug: this is not sent, unlike the
                        // observatory's. An ally in a network game does not
                        // see these places until the next saved game
                        // arrives.
                        gpGame->SetVisibility(x, y, zEye, giCurPlayer,
                                              10, false);
                        if (human_player) {
                            map_origin.x = x - gScreen.heroColumn;
                            map_origin.y = y - gScreen.heroRow;
                            map_origin.z = zEye;
                            CompleteDraw(false);
                            UpdateRadar(true, true, false, false, false);
                            UpdateScreen();
                            GameTime::DelayTil(GameTime::Get() + 2000);
                        }
                    }
                }
            }
        }
        map_origin = old_origin;
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen();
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
        do_event_lith_one_way(current_hero, cell, point, human_player);
        break;
    case LITH_ONEWAY_EXIT:
        if (!human_player)
            break;
        NormalDialog((*AdventureEventText)[
                         ADV_EVENT_TEXT_LITH_ONEWAY_EXIT_BLOCKED],
                     NORMAL_DIALOG_DEFAULT);
        break;
    case LITH_TWOWAY:
        do_event_lith_two_way(current_hero, cell, point, human_player);
        break;
    case WHIRLPOOL:
        DoWhirlpool(current_hero);
        do_event_whirlpool(current_hero, cell, point, human_player);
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
        // The engine asks the scripts a second time here (Enter2Monster2,
        // 0x4A9475). Only Plunder draws again.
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
                ObjectMessage((*AdventureEventText)[
                                  ADV_EVENT_TEXT_OBELISK]);
                ViewPuzzle();
            } else {
                ComputeUALoc(current_hero->playerOwner);
            }
        } else if (human_player) {
            ObjectMessage((*AdventureEventText)[
                              ADV_EVENT_TEXT_OBELISK_VISITED]);
        }
        break;
    case OBSERVATORY:
        if (human_player)
            ObjectMessage((*AdventureEventText)[
                              ADV_EVENT_TEXT_OBSERVATORY]);
        if (gbRemoteOn) {
            CSetVisibilityMsg msg(point, giCurPlayer,
                                  OBSERVATORY_VISIBILITY_RADIUS);
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              giCurPlayer, OBSERVATORY_VISIBILITY_RADIUS, false);
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen();
        }
        break;
    case PILLAR_OF_FIRE:
        if (human_player)
            ObjectMessage((*AdventureEventText)[
                              ADV_EVENT_TEXT_PILLAR_OF_FIRE]);
        if (gbRemoteOn) {
            CSetVisibilityMsg msg(point, giCurPlayer,
                                  OBSERVATORY_VISIBILITY_RADIUS);
            TransmitRemoteData(&msg, NET_MESSAGE_RECIPIENT_ALL, false, true);
        }
        gpGame->SetVisibility(point.x, point.y, point.z,
                              giCurPlayer, OBSERVATORY_VISIBILITY_RADIUS, false);
        if (human_player) {
            CompleteDraw(false);
            UpdateScreen();
        }
        break;
    case OCEAN_BOTTLE:
        if (!human_player)
            break;
        if (cell->extraInfo != -1) {
            if (gpGame->signPool[cell->extraInfo].hasText) {
                NormalDialog(gpGame->signPool[cell->extraInfo].signText.shown(MAP_TEXT_SIGN, point),
                             NORMAL_DIALOG_DEFAULT);
            } else {
                NormalDialog(cRandomSignText[point.x % kNumRandomSigns],
                             NORMAL_DIALOG_DEFAULT);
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
    case MARKET_OF_TIME:
        break;
    case PYRAMID:
        if (!Era::plugins() || !cell->objectIndex)
            do_event_pyramid(current_hero, cell, point, human_player);
        break;
    case RALLY_FLAG:
        DoEventRallyFlag(current_hero, cell, human_player);
        break;
    case REFUGEE_CAMP:
        DoEventRefugeeCamp(current_hero, cell, human_player);
        break;
    case RESOURCE:
        DoEventResource(cell, current_hero, point, human_player, visit);
        break;
    case SANCTUARY:
        if (!human_player)
            break;
        ObjectMessage((*AdventureEventText)[
                          ADV_EVENT_TEXT_SANCTUARY]);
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
        if (cell->extraInfo != -1)
            NormalDialog(Era::signLine(*cell,point), NORMAL_DIALOG_DEFAULT);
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
        advWindow->UpdateHeroLocators();
        break;
    case TEMPLE:
        DoEventTemple(current_hero, cell, human_player);
        break;
    case THIEVES_DEN: {
        if (!human_player)
            break;
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        ObjectMessage((*AdventureEventText)[
                          ADV_EVENT_TEXT_THIEVES_DEN]);
        TThievesGuildWindow* guildWindow =
            new TThievesGuildWindow(99);
        if (!guildWindow)
            MemError();
        guildWindow->DoModal(false);
        delete guildWindow;
        RedrawAdvScreen();
        break;
    }
    case TOWN: {
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        TownEvent(cell, point, human_player);
        break;
    }
    case TRADING_POST:
        if (!human_player)
            break;
        DoTradingPost();
        break;
    case TRAINING_GROUNDS:
        DoEventTrainingGrounds(current_hero, cell, point, human_player);
        break;
    case TREASURE_CHEST:
        DoEventTreasure(current_hero, cell, point, human_player, visit);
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
                         NORMAL_DIALOG_DEFAULT);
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
        if (exitCell->type == UNDERGROUND_GATE &&
            Era::crossing(*current_hero, point, exit_point, human_player))
            gpAdvManager->TeleportTo(current_hero, exit_point, NULL, false, true, false);
        break;
    }
    case UNIVERSITY:
        // ERA marks the building as visited, for the computer as well.
        if (Era::plugins())
            cell->SetCellVisited(current_hero->playerOwner);
        if (!human_player || gbGoSolo) {
            AI_visit_university(current_hero,
                                cell->get_university());
            break;
        }
        gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
        gpMouseManager->ShowPointer(true);
        {
            type_university_window university_window(
                current_hero, cell->get_university(), false,
                Era::plugins() && cell->objectIndex > 0 ? Era::kindName(cell) : NULL);
            university_window.CenterWindow();
            university_window.DoModal(false);
        }
        gpGame->SetInfoFlag(UniversityInfo, giCurPlayer);
        NoteUniversityVisit(cell->get_university(), giCurPlayer);
        break;
    case WAGON:
        DoEventWagon(current_hero, cell, human_player);
        break;
    case WAR_MACHINE_FACTORY:
        if (!human_player) {
            AI_visit_war_factory(current_hero);
            break;
        }
        // With object messages in the status panel the factory opens its
        // recruit window without asking.
        if (ObjectMessagesInPanel()) {
            gpMouseManager->ShowPointer(true);
        } else {
            NormalDialog((*AdventureEventText)[
                             ADV_EVENT_TEXT_WAR_MACHINE_FACTORY_PROMPT],
                         NORMAL_DIALOG_YESNO);
        }
        if (ObjectMessagesInPanel()
            || gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT) {
            i16 num = 4000;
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
    Era::visited(*current_hero, point, human_player);
}

// A band beside the way stops the hero. For the scripts this is a visit like
// any other, before and after it (Enter2Monster, 0x4813CA).
void advManager::MeetAdjacentMonster(NewmapCell* cell, hero* current_hero,
                                     type_point point, bool human_player)
{
    Era::AdventureVisit visit(*current_hero, *cell, point);
    if (!Era::visiting(*current_hero, point, human_player)) {
        visit.resume(current_hero, cell);
        if (visit.refresh(current_hero, cell))
            DoEventWanderingMonster(cell, current_hero, point, human_player);
        Era::visited(*current_hero, point, human_player);
    } else if (visit.resume(current_hero, cell, false)) {
        Era::visited(*current_hero, point, human_player);
    }
    // The original draws neither panel again after this fight. The rules pay
    // out goods here, and the player has to see them.
    if (human_player && Era::plugins()) {
        Era::refreshMapLocators();
        Era::refreshMapResources();
    }
}

void advManager::DoEvent(NewmapCell* eventCell, type_point point)
{
    TBattleSaver::ObjectVisited();
    hero* thisHero = gpGame->GetCurrHero();

    Reseed();
    EventSound(eventCell);
    DispatchEvent(thisHero, eventCell, point, true);

    UpdateRadar(true, true, false, false, false);
    advWindow->UpdateHeroLocators(KEEP_LOCATOR_TOP, true, false);
    advWindow->UpdateTownLocators(KEEP_LOCATOR_TOP, true, false);
    advWindow->UpdateQuestLogButton(true);
    advWindow->UpdateSpellButton(thisHero);
    advWindow->UpdateSleepButton(thisHero);
    UpdBottomView(true, true, true);
    advWindow->UpdateResourceDisplay(true, true);

    if (!gpSoundManager->MP3Playing)
        gpSoundManager->ResumeStream();
    Era::refreshRoute();
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(END_GAME_FORCE_NONE);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(END_GAME_FORCE_NONE);
}

// The anchor is the bottom-right tile. Walk left and up from it, skipping
// the part of the footprint outside the map. A tile may still contain
// other objects after this one is removed.
void advManager::EraseObj(NewmapCell* thisCell, type_point point,
                          bool record)
{
    i32 objectToErase = thisCell->object_type_index;
    if (objectToErase == -1)
        return;
    if (objectToErase < 0 || objectToErase >= map->Objects.size())
        return;

    CObject* object = &map->Objects[objectToErase];
    CObjectType* ObjType = &map->ObjectTypes[object->TypeID];

    if (record)
        gpGame->record_erase_object(thisCell, point);
    if (Era::plugins() && (thisCell->type == MONSTER || ObjType->Type == MONSTER))
        Era::forgetTroops(point);

    for (i32 iy = 0; iy < ObjType->Height; iy++) {
        if (object->y - iy < 0 || object->y - iy >= MAP_HEIGHT)
            continue;
        for (i32 Horiz = 0; Horiz < ObjType->Width; Horiz++) {
            if (object->x - Horiz < 0 || object->x - Horiz >= MAP_WIDTH)
                continue;
            NewmapCell* cell = map->cell(object->x - Horiz,
                                             object->y - iy, object->z);
            for (std::vector<NewmapCell::TObjectCell>::iterator entry = cell->ObjectCellList.begin();
                 entry != cell->ObjectCellList.end(); entry++) {
                if (entry->ObjectIndex == objectToErase) {
                    cell->ObjectCellList.erase(entry);
                    break;
                }
            }
            map->CalculateCellExtra(*cell, false);
        }
    }

    // 0x4AA9B3. A hero can uncover a boat. Put the visitors back in
    // reverse order after clearing the number of the object below them.
    hero* standing = NULL;
    boat* moored = NULL;
    const bool plugins = Era::plugins();
    if (plugins) {
        if (thisCell->type == HERO && thisCell->extraInfo < kNumHeroes) {
            standing = gpGame->GetHero(thisCell->GetHeroId());
            standing->restore_cell();
        }
        if (thisCell->type == BOAT && thisCell->extraInfo < gpGame->boatPool.size()) {
            moored = gpGame->GetBoat(thisCell->extraInfo);
            moored->restore_cell();
        }
    }
    thisCell->extraInfo = -1;
    if (moored)
        moored->obscure_cell();
    if (standing)
        standing->obscure_cell();
    // The hook at 0x4AA9BF reads the record argument saved at 0x4AA820.
    if (record || !plugins)
        gpGame->SetupAdjacentMons();

    CMCEraseObject change(point);
    SendMapChange(&change);

    SetEnvironmentOrigin(get_map_center(), 1);
}

void advManager::TownSwap(hero* leftHero, hero* rightHero)
{
    exchange_spells(leftHero, rightHero);
    HeroSwap(leftHero, rightHero, false);
}

void advManager::HeroSwap(hero* leftHero, hero* rightHero, bool redraw)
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
    if (redraw)
        RedrawAdvScreen();
}

void advManager::TownEvent(NewmapCell* cell, type_point point,
                           bool human_player)
{
    i32 winner;
    i32 town_id = gpGame->GetTownId(point.x, point.y, point.z);
    town* thisTown = gpGame->GetTown(town_id);
    hero* currentHero = gpGame->GetCurrHero();
    hero* defender;
    i32 current_owner = thisTown->playerOwner;

    DemobilizeCurrHero();

    if (gpGame->OnSameTeam(thisTown->playerOwner, giCurPlayer)) {
        if (thisTown->playerOwner == giCurPlayer
                && gpGame->sMapHeader.m_victoryCondition
                       .CheckForArtifactTransportWin(currentHero, point))
        {
            CheckEndGame(END_GAME_FORCE_NONE);
            return;
        }
        if (human_player)
            thisTown->View(0);
        else
            AI_enter_town(currentHero, thisTown);
    } else if (thisTown->get_army().HasCreatures() || Era::companyWorth(thisTown->garrisonHero) > 0
               || (thisTown->occupyingHero >= 0
                   && thisTown->occupyingHero != currentHero->id)) {
        armyGroup* enemy_army = NULL;

        if (thisTown->occupyingHero >= 0) {
            defender = gpGame->GetHero(thisTown->occupyingHero);
            if (thisTown->garrisonHero >= 0) {
                winner = DoCombat(point, currentHero, &currentHero->heroArmy,
                                  defender->playerOwner, NULL, defender,
                                  &defender->heroArmy);
                currentHero->CheckLevel();
                CheckEndGame(END_GAME_FORCE_NONE);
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
                          thisTown->playerOwner, thisTown, defender, enemy_army);
        if (winner == COMBAT_WINNER_LEFT) {
            thisTown->garrisonHero = eHeroNone;
            Era::claimTown(currentHero, *thisTown);
            thisTown->destroy_extra_capitol();
            if (gpGame->sMapHeader.m_lossCondition.CheckForDefeatedTownLoss(
                    current_owner, thisTown))
                CheckEndGame(END_GAME_FORCE_NONE);
            if (gbGameOver)
                return;
            UpdateRadar(true, true, false, false, false);
            advWindow->UpdateHeroLocators();
            advWindow->UpdateTownLocators();
        }
    } else {
        if (thisTown->garrisonHero > eHeroNone) {
            hero* garrison = gpGame->GetHero(thisTown->garrisonHero);
            HeroLoses(garrison, FIZZLE_SKIP);
            thisTown->garrisonHero = eHeroNone;
        }
        Era::claimTown(currentHero, *thisTown);
        thisTown->destroy_extra_capitol();
        gpGame->sMapHeader.m_lossCondition.CheckForDefeatedTownLoss(current_owner,
                                                                 thisTown);
        CheckEndGame(END_GAME_FORCE_NONE);
        if (gbGameOver)
            return;
        UpdateRadar(true, true, false, false, false);
        advWindow->UpdateHeroLocators();
        advWindow->UpdateTownLocators();
        if (gpGame->sMapHeader.m_victoryCondition
                .CheckForArtifactTransportWin(currentHero, point))
        {
            CheckEndGame(END_GAME_FORCE_NONE);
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
    CheckEndGame(END_GAME_FORCE_NONE);
}

void advManager::EventSound(i32 eventID, i32 extraInfo)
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
        // Retail bug: the Freelancer's Guild is missing from this whole
        // list. A visit to it is silent, while the other places to trade
        // have a sound.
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

    if (!sample_name.empty())
        launch_sample(sample_name.c_str());
}

i16 advManager::RecruitEvent(hero* who, TCreatureType creature, i16 available)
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
    i32 id = gpGame->GetGeneratorId(point.x, point.y, point.z);
    generator& currentGenerator = gpGame->generatorPool[id];

    if (currentGenerator.get_owner() == giCurPlayer) {
        bool canRecruit = false;
        i32 i;
        std::string result;

        for (i = 0; i < GENERATOR_CREATURE_SLOTS; i++) {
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
                                   currentGenerator.population[i])) {
                result += format_string((*GameText)[GENERAL_TEXT_RECRUIT_INSUFFICIENT_PROVISIONS_FORMAT],
                    GetArmyName(creature, currentGenerator.population[i]));
                continue;
            }

            currentGenerator.population[i] = 0;
        }

        if (result.length() > 0) {
            NormalDialog(result.c_str(), NORMAL_DIALOG_DEFAULT);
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

i32 advManager::CreatureBankEvent(hero* who, NewmapCell* cell, const char* cText, type_point point, bool human_player)
{
    i32 winner;
    type_creature_bank& bank = cell->get_creature_bank();
    TCreatureType leader_monster = eCreatureNone;
    i32 creature_count = bank.guards.get_creature_total();
    i32 i;

    if (human_player) {
        i32 value;
        i32 best = 0;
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

    DemobilizeCurrHero();
    // The same battle on both levels of a mirrored map.
    const i32 seedLevel = gMirroredMap.active ? i32(MAP_LEVEL_SURFACE) : point.z;
    i32 seed = point.x * 0x29875 + point.y * 0x36814 + seedLevel * 0x3d0b5
               + 0x14075;
    SRand(seed);
    {
        Era::BankFight fight(cell);
        winner = DoCombat(point, who, &who->heroArmy, NO_PLAYER, NULL, NULL,
                          &bank.guards, seed, true, fight.surrounded());
    }
    MobilizeCurrHero();
    if (winner != COMBAT_WINNER_LEFT)
        return 0;
    Era::BankPrizes prizes(*who, *cell, point);
    if (human_player) {
        std::vector<type_dialog_resource> resources;
        std::vector<std::string> reward_strings;
        type_dialog_resource resource;
        i32 i;
        std::string result;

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
                    "%d %s",
                    resource.qualifier, gResourceNames[i]);
                reward_strings.push_back(result);
            }
        }

        if (prizes.bars()) {
            if (!resources.empty() && resources.back().resource == RES_SMALL_GOLD)
                resources.back().resource = GOLD;
            Era::addPicture(resources, ABANDONED, prizes.bars());
            reward_strings.push_back(Era::numberText(prizes.bars()) + " " + gResourceNames[ABANDONED]);
        }
        result = reward_strings.empty() ? std::string() : reward_strings[0];
        for (i = 1; i < reward_strings.size(); i++) {
            if (i == reward_strings.size() - 1)
                result += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                result += ", ";
            result += reward_strings[i];
        }

        std::string reward_text = Era::bankMessage(*cell, Era::BankVictory,
            (*AdventureEventText)[ADV_EVENT_TEXT_CREATURE_BANK_REWARD_FORMAT],
            GetArmyName(leader_monster, creature_count), result.c_str());
        prizes.describe(*who, reward_text, resources);
        extended_dialog(reward_text.c_str(), resources);
    }

    if (bank.reward_creatures > 0) {
        if (!who->heroArmy.Add(bank.reward_creature, bank.reward_creatures)) {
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
        who->GiveArtifact(artifact);
    }

    prizes.giveBars(who->playerOwner);
    for (i = 0; i <= GOLD; i++)
        who->GiveResource(i, bank.resources[i]);

    cell->creature_bank_info.empty = 1;
    who->CheckLevel();
    return 1;
}

void advManager::do_event_undead_lair(hero* current_hero, NewmapCell* cell, const char* question_text, const char* empty_text, const char* reward_text, u32 visited_flag, type_point point)
{
    bool human_player = current_hero->belongs_to_human();
    if (human_player) {
        if (!Era::askLair(question_text, cell->get_creature_bank().guards, cell->creature_bank_info.empty))
            return;
    } else if (AI_value_of_event(current_hero, point) <= 0) {
        return;
    }

    cell->SetCellVisited(current_hero->playerOwner);
    if (cell->creature_bank_info.empty) {
        if (human_player) {
            const TObjectPanelMessage panel(TObjectPanelMessage::LAYOUT_ICONS,
                                            "", RES_BAD_MORALE, 0);
            ObjectMessage(empty_text, RES_BAD_MORALE, 0, const_no_resource, 0,
                          &panel);
        }
        if (!(current_hero->flags & visited_flag)) {
            current_hero->flags |= visited_flag;
            current_hero->moraleBonus--;
        }
        return;
    }

    CreatureBankEvent(current_hero, cell, "", point,
                      human_player);
}

i32 advManager::CombatMonsterEvent(hero* who, TCreatureType monType, i32* numMons,
                                   NewmapCell* eventCell, type_point point,
                                   TCreatureType monType2, i32 numMons2,
                                   i32 numGroups2, TCreatureType monType3,
                                   i32 numMons3, i32 numGroups3, bool band)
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
    static double threshold[armyGroup::ARMY_GROUP_SLOT_COUNT - 1] = {
        3.0, 2.0, 1.5, 1.0, 0.67, 0.5
    };
    static const i32 reorder_map[armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT][armyGroup::ARMY_GROUP_SLOT_COUNT] = {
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

    i32 i;
    i32 result;
    DemobilizeCurrHero();

    // The same battle on both levels of a mirrored map, fought on the
    // surface.
    if (gMirroredMap.active)
        point.z = MAP_LEVEL_SURFACE;
    const i32 event_seed = point.x * 0x3c907 + point.y * 0x4386d
                           + point.z * 0x4bb5f + 0x25ea7;
    SRand(event_seed);

    i32 numGroups;
    i32 combatValue = *numMons * akCreatureTypeTraits[monType].AI_value;
    if (monType2 != eCreatureNone)
        combatValue += numMons2 * akCreatureTypeTraits[monType2].AI_value;
    if (monType3 != eCreatureNone)
        combatValue += numMons3 * akCreatureTypeTraits[monType3].AI_value;

    // The two original queries can also spend two overflow rolls.
    who->heroArmy.get_AI_value();
    const double ratio = static_cast<double>(who->heroArmy.get_AI_value()) / combatValue;

    for (numGroups = armyGroup::ARMY_GROUP_SLOT_COUNT; numGroups > 2; numGroups--) {
        if (ratio < threshold[numGroups - 2])
            break;
    }

    // Rolls 1..20 remove a stack. The upper range includes both
    // endpoints, so 80..100 gives 21 chances to add one.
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
    i32 firstSlot = 0;
    for (i = 0; i < numGroups; i++) {
        army_group.armies[firstSlot + i] = monType;
        army_group.numTroops[firstSlot + i] = *numMons / numGroups
                                              + (*numMons % numGroups > i);
    }

    // With only one creature type, the middle stack has a 50% chance
    // to upgrade. For an even split, pick the later of the two middles.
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
        i32 tempNumTroops[armyGroup::ARMY_GROUP_SLOT_COUNT];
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

    Era::MixedBattle mix;
    bool mixed=monType2==eCreatureNone && monType3==eCreatureNone &&
        who && band && mix.begin(eventCell,point,army_group);
    result = DoCombat(point, who, &who->heroArmy, NO_PLAYER, NULL, NULL,
                      &army_group, event_seed, true, false, band);
    *numMons = mixed ? mix.finish(eventCell,point,army_group) : army_group.get_creature_total(monType);
    // "game bug fixes extended.dll" (0x4AC5F5) also counts the upgraded stack.
    const TCreatureType upgraded = Era::plugins() && !mixed ? UpgradedCreatureType(monType) : eCreatureNone;
    if (upgraded != eCreatureNone && upgraded != monType)
        *numMons += army_group.get_creature_total(upgraded);
    if (!Era::homeFight())
        MobilizeCurrHero();
    return result;
}

// Save the owner before Deallocate releases the hero.
void advManager::HeroLoses(hero* who, i32 vanish_sound)
{
    if (!who)
        return;

    CompleteDraw(false);
    UpdateScreen();

    i32 owner = who->playerOwner;
    who->Deallocate(true, false);
    FizzleCenter(vanish_sound);

    UpdateRadar(true, true, false, false, false);
    advWindow->UpdateHeroLocators();
    if (gpGame->sMapHeader.m_lossCondition.heroKilled(who, owner))
        CheckEndGame(END_GAME_FORCE_NONE);
}

void advManager::DoWhirlpool(hero* who)
{
    if (!gpGame->IsHuman(who->playerOwner))
        return;
    if (who->IsWieldingArtifact(eArtifactSeaCaptainsHat))
        return;

    i32 i;
    i32 weakestValue = 99999999;
    i32 weakestArmy = -1;
    for (i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        if (who->heroArmy.numTroops[i] > 0) {
            i32 value = who->heroArmy.numTroops[i]
                * akCreatureTypeTraits[who->heroArmy.armies[i]].baseFightValue;
            if (value < weakestValue) {
                weakestValue = value;
                weakestArmy = i;
            }
        }
    }

    if (weakestArmy < 0)
        return;
    if (who->heroArmy.GetNumArmies() > 1) {
        who->heroArmy.numTroops[weakestArmy] >>= 1;
        if (!who->heroArmy.numTroops[weakestArmy])
            who->heroArmy.armies[weakestArmy] = eCreatureNone;
    } else if (who->heroArmy.numTroops[weakestArmy] > 1) {
        who->heroArmy.numTroops[weakestArmy] >>= 1;
    }

    NormalDialog((*AdventureEventText)[ADV_EVENT_TEXT_WHIRLPOOL], NORMAL_DIALOG_DEFAULT);
}

void advManager::FizzleCenter(i32 whichSound)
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
                Random(1, PICKUP_SAMPLE_COUNT));
        break;
    default:
        return;
    }
    launch_sample(gText);
    gpMouseManager->HidePointer();
    // Seven cells square, with the hero in the middle one.
    const i32 fizzleReach = 3;
    const i32 fizzleSize = (2 * fizzleReach + 1) * ADV_TILE_SIZE;
    const i32 fizzleTime = 0x41;
    const i32 fizzleX = (gScreen.heroColumn - fizzleReach) * ADV_TILE_SIZE;
    const i32 fizzleY = (gScreen.heroRow - fizzleReach) * ADV_TILE_SIZE;
    gpWindowManager->SaveFizzleSourceX(fizzleX, fizzleY, fizzleSize, fizzleSize);
    CompleteDraw(false);
    gpWindowManager->FizzleForwardX(fizzleX, fizzleY, fizzleSize, fizzleSize,
                                    fizzleTime);
    gpMouseManager->ShowPointer(false);
}

void advManager::DoAIEvent(NewmapCell* cell, hero* current_hero, type_point point)
{
    if (point.x == current_hero->targetX
        && point.y == current_hero->targetY
        && point.z == current_hero->targetZ)
        current_hero->targetX = current_hero->targetY = NO_HERO_TARGET;

    current_hero->currMobility--;
    current_hero->currMobility = max(current_hero->currMobility, 0);
    DispatchEvent(current_hero, cell, point, false);

    if (current_hero->playerOwner != NO_PLAYER) {
        current_hero->CheckLevel();
    }
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures())
        CheckEndGame(END_GAME_FORCE_NONE);
    if (gpGame->sMapHeader.m_victoryCondition.CheckForTotalResources())
        CheckEndGame(END_GAME_FORCE_NONE);
}

i32 advManager::DoNetCombat(CNetMsg* netMsg)
{
    type_point point;
    hero* leftHero = NULL;
    armyGroup* leftArmyGroup = NULL;
    town* rightTown = NULL;
    hero* rightHero = NULL;
    armyGroup* rightArmyGroup = NULL;
    i32 right_player = NO_PLAYER;
    i32 iSeed;
    i32 iFromWho;
    i8 iWinner;

    CCombatInitMsg combatInitMsg;
    combatInitMsg.receive(netMsg);

    if (platform::isMinimized())
        platform::restoreWindow();
    platform::raiseWindow();

    ReceiveHeroTownData(&combatInitMsg, &iFromWho, point,
                        &leftHero, &leftArmyGroup, &right_player,
                        &rightTown, &rightHero, &rightArmyGroup,
                        &iSeed, &iWinner,
                        &gbRetreatWin, &gbSurrenderWin);

    i32 leftPlayer = leftHero->playerOwner;
    if (gbRemoteOn && !gbThisNetGotAdventureControl) {
        if (rightHero)
            SetHeroContext(rightHero->id, BETWEEN_HERO_MOVES, true);
        else if (rightTown)
            SetTownContext(rightTown->id, true);
    }

    iWinner = DoCombat(point, leftHero, leftArmyGroup, right_player,
                      rightTown, rightHero, rightArmyGroup, iSeed, false);

    if (!gpGame->IsHuman(leftPlayer))
        SendHeroTownData(point, leftHero, leftArmyGroup, right_player,
                         rightTown, rightHero, rightArmyGroup, iSeed,
                         iFromWho, iWinner,
                         gbRetreatWin, gbSurrenderWin);

    // Retail bug: the result of the battle is thrown away here. The town
    // and the hero of the defender keep their army from before the battle
    // until the next saved game arrives.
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
    CTurnDurationPause()
    {
        g_turnDuration.Pause();
        if (gbGoSolo) {
            gpGame->player[giSoloPos].isLocal = true;
            gpGame->player[giSoloPos].isHuman = true;
        }
    }

    ~CTurnDurationPause()
    {
        g_turnDuration.Resume();
        if (gbGoSolo && giCurPlayer == giSoloPos) {
            gpGame->player[giSoloPos].isLocal = false;
            gpGame->player[giSoloPos].isHuman = false;
        }
    }
};

// Both sides as they were before a battle, to have it fought again.
class TBattleStart {
public:
    TBattleStart()
        : m_cheater(gpGame->bIsCheater), m_campaignCheater(gpGame->sCampaign.is_cheater())
    {
    }

    void Remember(ECombatSide side, hero* who, armyGroup* army, i32 player)
    {
        m_hero[side] = who;
        if (who)
            m_heroBefore[side] = *who;
        m_army[side] = army;
        if (army)
            m_armyBefore[side] = *army;
        m_player[side] = player;
        m_gold[side] = player >= 0 ? gpGame->player[player].resources[GOLD] : 0;
    }

    // Gold changes hands when a hero surrenders.
    void PutBack() const
    {
        for (i32 side = 0; side < combatManager::NUM_SIDES; side++) {
            if (m_hero[side])
                m_hero[side]->UndoBattle(m_heroBefore[side]);
            if (m_army[side])
                *m_army[side] = m_armyBefore[side];
            if (m_player[side] >= 0)
                gpGame->player[m_player[side]].resources[GOLD] = m_gold[side];
        }
        gpGame->bIsCheater = m_cheater;
        gpGame->sCampaign.bIsCheater = m_campaignCheater;
    }

private:
    hero* m_hero[combatManager::NUM_SIDES];
    hero m_heroBefore[combatManager::NUM_SIDES];
    armyGroup* m_army[combatManager::NUM_SIDES];
    armyGroup m_armyBefore[combatManager::NUM_SIDES];
    i32 m_player[combatManager::NUM_SIDES];
    i32 m_gold[combatManager::NUM_SIDES];
    i8 m_cheater;
    bool m_campaignCheater;
};

// With HD+ a battle of a player's against the computer or neutrals can be
// fought again, by hand, from the results window:
//
//   quick battle ----> results ----> take the result
//                         |  ^
//              cancel     v  |
//               both sides put back, the battle fought by hand
//
// Without a quick battle first, the offer is made in a single-player game
// only; in a hot-seat game it is made once. Network games are left out:
// there HD offers it by a rule of the lobby.
i32 advManager::DoCombat(type_point point, hero* leftHero,
                         armyGroup* leftArmyGroup, i32 iRightPlayer,
                         town* rightTown, hero* rightHero,
                         armyGroup* rightArmyGroup, i32 iSeed,
                         bool bFinishHeroes, bool alternate_layout,
                         bool band)
{
    CTurnDurationPause turnDurationPause;
    TBattleSaver::BattleStarts();
    // The HD edition shows the attacking local hero's panel on the
    // adventure screen as the battle starts.
    if (gHDOptions.active && leftHero
        && leftHero->playerOwner == gpGame->GetLocalPlayerGamePos()
        && gpGame->GetLocalPlayer()->currHero != eHeroNone) {
        BottomViewOverride = BVTYPE_HERO;
        UpdBottomView(false, true, true);
    }

    gpCombatManager->m_replayOffered = false;
    gpCombatManager->m_replayChosen = false;
    if (!gHDOptions.hdPlus || gbRemoteOn)
        return FightBattle(point, leftHero, leftArmyGroup, iRightPlayer,
                           rightTown, rightHero, rightArmyGroup, iSeed,
                           bFinishHeroes, alternate_layout, band);

    // A hero who stands in an ally's town defends it for the hero's own
    // player. The original gave the battle to the town's owner, so a
    // player's hero in a computer ally's town was played by the computer.
    const i32 leftPlayer = leftHero ? leftHero->playerOwner : NO_PLAYER;
    if (rightHero)
        iRightPlayer = rightHero->playerOwner;
    // Between computers, such a hero fights without the town's walls while
    // the town keeps creatures that found no place in the hero's army.
    if (rightTown && rightTown->occupyingHero >= 0) {
        hero* visitor = gpGame->GetHero(rightTown->occupyingHero);
        if (visitor != leftHero && visitor->playerOwner != rightTown->playerOwner
            && !gpGame->IsLocalHuman(visitor->playerOwner)
            && !gpGame->IsLocalHuman(leftPlayer)) {
            rightHero = visitor;
            iRightPlayer = visitor->playerOwner;
            if (rightTown->get_army().GetNumArmies() > 0)
                rightTown = NULL;
        }
    }

    // The HD edition starts every battle from its own quick combat setting,
    // but two players at one computer fight theirs by hand.
    const bool leftIsHuman = leftPlayer >= 0 && gpGame->IsHuman(leftPlayer);
    const bool rightIsHuman = iRightPlayer >= 0 && gpGame->IsHuman(iRightPlayer);
    gConfig.QuickCombat = gHDOptions.quickCombat && !(leftIsHuman && rightIsHuman);

    const bool hotSeat = iMPNetProtocol == MP_HOTSEAT;
    if (leftIsHuman == rightIsHuman || gbGoSolo || (hotSeat && !gConfig.QuickCombat))
        return FightBattle(point, leftHero, leftArmyGroup, iRightPlayer,
                           rightTown, rightHero, rightArmyGroup, iSeed,
                           bFinishHeroes, alternate_layout, band);

    TBattleStart start;
    start.Remember(COMBAT_ATTACKER, leftHero, leftArmyGroup, leftPlayer);
    start.Remember(COMBAT_DEFENDER, rightHero, rightArmyGroup, iRightPlayer);
    gpCombatManager->m_replayOffered = true;
    i32 winner = FightBattle(point, leftHero, leftArmyGroup, iRightPlayer,
                             rightTown, rightHero, rightArmyGroup, iSeed,
                             bFinishHeroes, alternate_layout, band);
    while (gpCombatManager->m_replayChosen) {
        gpCombatManager->m_replayChosen = false;
        gpCombatManager->m_replayOffered = !hotSeat;
        gConfig.QuickCombat = false;
        start.PutBack();
        winner = FightBattle(point, leftHero, leftArmyGroup, iRightPlayer,
                             rightTown, rightHero, rightArmyGroup, iSeed,
                             bFinishHeroes, alternate_layout, band);
    }
    gpCombatManager->m_replayOffered = false;
    return winner;
}

// Quick combat resolves locally. In a network battle the other player
// may send back the result. Close the waiting dialog before joining the
// normal victory and defeat handling at combatFinished.
//
// While the rules run they keep more of a battle than both sides: what
// they remember, the talents and gifts drawn for it, a leader found for
// it. Then the battle is fought again in here, between the preparations
// and the result, and m_replayChosen stays false.
i32 advManager::FightBattle(type_point point, hero* leftHero,
                            armyGroup* leftArmyGroup, i32 iRightPlayer,
                            town* rightTown, hero* rightHero,
                            armyGroup* rightArmyGroup, i32 iSeed,
                            bool bFinishHeroes, bool alternate_layout,
                            bool band)
{
    // WoG's G2B_Prepare sees the map before DoCombat puts the hero
    // back on it for the battle save and rematch (Monsters.cpp 2301).
    if (Era::plugins())
        DemobilizeCurrHero();
    // The HD edition's save before the battle has been written by now.
    if (!TBattleSaver::Active() && !gbGoSolo)
        Era::saveBeforeBattle(leftHero);
    Era::BattleEmissaries emissaries(leftHero, rightHero);
    Era::BattlePreparation preparation(leftHero, iRightPlayer);
    const i32 iLeftPlayer = leftHero ? leftHero->playerOwner : NO_PLAYER;
    const bool rightHuman = iRightPlayer >= 0 && gpGame->IsHuman(iRightPlayer);
    const bool leftHuman = iLeftPlayer >= 0 && gpGame->IsHuman(iLeftPlayer);
    // A rule may give the band a leader when it hears of the fight.
    const bool wild = leftHuman && !gbGoSolo &&
        !rightHero && !rightTown && iRightPlayer < 0 && rightArmyGroup && band &&
        gpGame->get_cell(point)->type == MONSTER;
    Era::WanderingLeader visitor(wild);
    hero* guest = NULL;
    hero* summoner = NULL;
    bool abandoned = false;
    Era::BattleGear gear;
    Era::Encounter encountered(leftHero, rightHero, leftArmyGroup, rightArmyGroup, iRightPlayer, point);
    Era::SpellLoans loans;
    const bool anyField = iSeed == RANDOM_COMBAT_SEED;
    if (anyField)
        iSeed = Random(1, 1000);
    DemobilizeCurrHero();
    Reseed();

    preparation.engage(leftHero, rightHero, leftArmyGroup, rightArmyGroup);
    bool replay = false;
    if (gbGoSolo && gbGoSoloTest)
        replay = true;
    const bool computers = preparation.fullBattle();
    const i32 iSavePlayer = giCurPlayer;
    const i32 bSaveShowIt = bShowIt;
    if (preparation.shortcut() != COMBAT_WINNER_NONE) {
        gpCombatManager->winner = preparation.shortcut();
        gpCombatManager->SkeletonsCreated = 0;
        goto combatFinished;
    }
    // A rule may have found another leader for the attacker's own army. The
    // army pointer remains bound to the hero.
    if (encountered.deputy()) {
        summoner = leftHero;
        leftHero = encountered.deputy();
    }
    encountered.fights(COMBAT_ATTACKER, leftHero);
    // A rule may just have given the band a leader.
    if (wild)
        guest = visitor.take(*rightArmyGroup);
    if (guest)
        rightHero = guest;
    encountered.fights(COMBAT_DEFENDER, rightHero);
    loans.close();
    Era::forgetPlacement(leftHero, rightHero);
    if (computers)
        gConfig.QuickCombat = true;
    if (!rightHuman && !leftHuman && !replay && !computers) {
        NewmapCell* target = gpGame->get_cell(point);
        // Retail bug: a battle without a human player leaves before the
        // quests are told who was defeated. The winner gets no credit for a
        // quest to defeat them, and monsters that are gone can never be
        // defeated again.
        const bool leftWon = AI_quick_combat(
            leftHero, rightHero, *rightArmyGroup, rightTown, target);
        if (Era::plugins() && gpCombatManager)
            gpCombatManager->winner = leftWon ? COMBAT_WINNER_LEFT : COMBAT_WINNER_RIGHT;
        const i32 winningPlayer = leftWon ? iLeftPlayer : iRightPlayer;
        const hero* loser = leftWon ? rightHero : leftHero;
        if (gpGame->sMapHeader.m_victoryCondition.CheckForHeroDefeatWin(
                winningPlayer, loser))
            CheckEndGame(END_GAME_FORCE_NONE);
        MobilizeCurrHero();
        // G2B_After follows the whole estimate too. Human AI (AMER)
        // restores losses before 725 can hire a defeated hero.
        encountered.fought(leftWon ? COMBAT_ATTACKER : COMBAT_DEFENDER, true, false);
        // A simulated loss dismisses the hero even without bFinishHeroes.
        // ERA disables flight in this route (AI aftermath at 0x426F41).
        encountered.fought(leftWon ? COMBAT_DEFENDER : COMBAT_ATTACKER, false, false);
        return leftWon ? COMBAT_WINNER_LEFT : COMBAT_WINNER_RIGHT;
    }

    if (!computers) {
        gpMouseManager->SetPointer(mouseManager::DEFAULT_WAIT_POINTER,
                                   mouseManager::DEFAULT_SET);
        gpMouseManager->ShowPointer(true);
    }
    gbInCombat = 1;

    if (iLeftPlayer >= 0 && iRightPlayer >= 0
        && gpGame->IsHuman(iRightPlayer)) {
        if (!gpGame->IsLocalHuman(iRightPlayer)) {
            iCombatControlNetPos[COMBAT_ATTACKER] =
                gpGame->GetLocalPlayerGamePos();
            iCombatControlNetPos[COMBAT_DEFENDER] = iRightPlayer;
            SendHeroTownData(point, leftHero, leftArmyGroup, iRightPlayer,
                             rightTown, rightHero, rightArmyGroup, iSeed,
                             iRightPlayer, 0, false, false);
            if (!gpGame->IsHuman(iLeftPlayer)) {
                i8 iWinner;
                i32 iFromWho;
                CWaitForRemoteBattleDlg dlg;
                dlg.Wait(iRightPlayer);
                if (dlg.m_combatInitMsgReceived) {
                    hero* tleftHero;
                    armyGroup* tleftArmyGroup;
                    i32 temp_right_player;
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

    {
        // Combat_BattleReplay.era puts its loop around the battle alone (0x75AEB0). What comes
        // before the first fight is not asked, drawn or paid for again: potions, cards, the
        // henchman, the leader of wild creatures and the visitor all stay.
        Era::Rematch rematch(leftHero, leftArmyGroup, iRightPlayer, rightTown, rightHero,
                             rightArmyGroup);
        // A battle inside another one cannot be put back by the rules.
        if (Era::plugins() && !rematch.ready())
            gpCombatManager->m_replayOffered = false;
        for (;;) {
            bShowIt = true;
            {
                gpCombatManager->SetupCombat(point, leftHero, leftArmyGroup, iRightPlayer,
                                             rightTown, rightHero, rightArmyGroup,
                                             point.x, point.y, iSeed, alternate_layout);
                // The WoG engine keeps computers from rearranging their armies (0x767BBC).
                if (!leftHuman && !Era::plugins())
                    AI_arrange_army_for_combat(leftHero, rightHero, *rightArmyGroup);
                if (!rightHuman && rightHero && !Era::plugins() && !Era::replaceTactics()
                    && rightHero->SSLevel[eSecSkillBattleTactics]
                           > leftHero->SSLevel[eSecSkillBattleTactics])
                    AI_arrange_army_for_combat(rightHero, leftHero, *leftArmyGroup);
                if (giHighMemBuffer > ADV_HIGH_MEMORY_THRESHOLD)
                    gAdvDisposeLevel = ADV_KEEP_GRAPHICS_HIGH_MEMORY;
                else if (giHighMemBuffer > 900)
                    gAdvDisposeLevel = ADV_KEEP_GRAPHICS;
                Era::BattleEquipment equipment(leftHero, rightHero, gpCombatManager);
                abandoned = !Era::fightOut(*gpCombatManager);
            }
            // An estimate or a canceled fight may have no last action.
            loans.end();
            if (abandoned || !rematch.again())
                break;
            // At one computer a battle can be fought again once.
            if (iMPNetProtocol == MP_HOTSEAT)
                gpCombatManager->m_replayOffered = false;
            preparation.retry();
            loans.again();
            if (anyField)
                iSeed = Random(1, 1000);
            bShowIt = bSaveShowIt;
            giCurPlayer = iSavePlayer;
            gpMouseManager->SetPointer(mouseManager::DEFAULT_WAIT_POINTER, mouseManager::DEFAULT_SET);
            gpMouseManager->ShowPointer(true);
        }
    }
    if (guest) {
        encountered.leave(COMBAT_DEFENDER);
        visitor.release();
        rightHero = guest = NULL;
    }
    if (abandoned)
        throw TLeaveGame(gGameCommand);
    gpMouseManager->SetPointer(ADV_ARROW_POINTER, mouseManager::ADVENTURE_SET);
    gpMouseManager->ShowPointer(true);
    gAdvDisposeLevel = ADV_RELEASE_GRAPHICS;
    if (gpCombatManager->m_replayChosen) {
        bShowIt = bSaveShowIt;
        giCurPlayer = iSavePlayer;
        gbInCombat = false;
        return gpCombatManager->winner;
    }
    // The visibility hook at 0x4AD4CC follows ReceiveHeroTownData in the
    // remote battle branch. In local play a level or a new scope can
    // reveal tiles, but simply fighting does not lift darkness.
    if (leftHero && !summoner)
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
    loans.end();
    const i32 iWinner = gpCombatManager->winner;
    const bool retreated = gbRetreatWin, surrendered = gbSurrenderWin;
    const bool escaped = retreated || surrendered;
    if (!summoner && iWinner != COMBAT_WINNER_LEFT)
        gpGame->worldMap.hero_defeated(leftHero->id, iRightPlayer);
    if (iWinner != COMBAT_WINNER_RIGHT) {
        if (rightHero && !guest)
            gpGame->worldMap.hero_defeated(rightHero->id, iLeftPlayer);
        else
            gpGame->worldMap.monster_defeated(point, iLeftPlayer);
    }
    VictoryConditionStruct& victory = gpGame->sMapHeader.m_victoryCondition;
    if (iWinner == COMBAT_WINNER_LEFT) {
        victory.CheckForHeroDefeatWin(iLeftPlayer, rightHero);
    } else if (iWinner == COMBAT_WINNER_RIGHT) {
        victory.CheckForHeroDefeatWin(iRightPlayer, summoner ? NULL : leftHero);
    } else if (iWinner == COMBAT_WINNER_NONE) {
        if (victory.CheckForHeroDefeatWin(iLeftPlayer, rightHero)
            || victory.CheckForHeroDefeatWin(iRightPlayer, summoner ? NULL : leftHero))
            CheckEndGame(END_GAME_FORCE_NONE);
    }

    if (gpCombatManager->SkeletonsCreated > 0 && iWinner == COMBAT_WINNER_LEFT
        && gpGame->IsLocalHuman(iLeftPlayer)) {
        sprintf(gText, "pickup%02d.82M", SRandom(1, PICKUP_SAMPLE_COUNT));
        SAMPLE2 sample = LoadPlaySample(gText);
        if (gpCombatManager->SkeletonsCreated == 1) {
            sprintf(gText, (*GameText)[GENERAL_TEXT_NECROMANCY_RAISE_ONE_FORMAT],
                    GetArmyName(gpCombatManager->skeleton_type,
                                CREATURE_NAME_SINGULAR));
        } else {
            sprintf(gText, (*GameText)[GENERAL_TEXT_NECROMANCY_RAISE_MANY_FORMAT],
                    gpCombatManager->SkeletonsCreated,
                    GetArmyName(gpCombatManager->skeleton_type));
        }
        const i32 raised = packWords(gpCombatManager->skeleton_type,
                                     gpCombatManager->SkeletonsCreated);
        if (ObjectMessagesInPanel()) {
            ShowObjectPanel(TObjectPanelMessage(
                TObjectPanelMessage::LAYOUT_ICONS,
                format_string("{%s}",
                    akSSkillTraits[eSecSkillNecromancy].m_name).c_str(),
                RES_MONSTER, raised));
        } else {
            NormalDialog(
                gText, NORMAL_DIALOG_DEFAULT, DIALOG_CENTER, DIALOG_CENTER,
                RES_MONSTER, raised, const_no_resource, 0,
                NORMAL_DIALOG_NO_SPECIAL, DIALOG_TIMEOUT_MS);
        }
        gpGame->sMapHeader.m_victoryCondition.CheckForTotalCreatures();
        ClearMemSample(sample);
    }

    if (bFinishHeroes) {
        switch (iWinner) {
        case COMBAT_WINNER_LEFT:
            if (guest || (rightTown && rightHero
                && rightTown->garrisonHero == rightHero->id))
                HeroLoses(rightHero, FIZZLE_SKIP);
            else
                HeroLoses(rightHero, FIZZLE_SOUND_KILL_FADE);
            break;
        case COMBAT_WINNER_RIGHT:
            // A rule's fight can run behind the open town window. The
            // visitor still leaves the town and the owner's hero list.
            if (!summoner)
                HeroLoses(leftHero, Era::homeFight() ? FIZZLE_SKIP : FIZZLE_SOUND_KILL_FADE);
            break;
        case COMBAT_WINNER_NONE:
            if (!summoner)
                HeroLoses(leftHero, Era::homeFight() ? FIZZLE_SKIP : FIZZLE_SOUND_KILL_FADE);
            if (guest || (rightTown && rightHero
                && rightTown->garrisonHero == rightHero->id))
                HeroLoses(rightHero, FIZZLE_SKIP);
            else
                HeroLoses(rightHero, FIZZLE_SOUND_KILL_FADE);
            break;
        }
    }

    bShowIt = bSaveShowIt;
    giCurPlayer = iSavePlayer;
    // Retail bug: the attacker in a network game is human too. After the
    // battle the defender waits without the waiting music, and the sounds
    // of map objects stay on during the opponent's turn.
    if (!gpCurPlayer->IsHuman()) {
        if (!gbRemoteOn)
            gpGame->ShowComputerScreen();
        gpGame->TurnOnAIMusic();
        SetNoDialogMenus(0);
    } else {
        SetNoDialogMenus(1);
    }
    if (!Era::homeFight())
        MobilizeCurrHero();
    if (bFinishHeroes) {
        gbRetreatWin = false;
        gbSurrenderWin = false;
    }
    gbInCombat = 0;
    if (gpMouseManager)
        gpMouseManager->ShowPointer(true);
    CheckEndGame(END_GAME_FORCE_NONE);

    // WoG stands around the whole of this function (0x4AD160, G2B_After). So its engine and
    // the scripts come last: the potions, then the numbered files from the highest number
    // down, then the others by name.
    const bool leftWon = iWinner == COMBAT_WINNER_LEFT, rightWon = iWinner == COMBAT_WINNER_RIGHT;
    // The victor hears of it first, the beaten hero once everything is paid. Who led the army
    // for another hero comes last in any case, since the price can be another fight.
    if (leftWon && !summoner)
        encountered.fought(COMBAT_ATTACKER, true, false);
    if (rightWon)
        encountered.fought(COMBAT_DEFENDER, true, false);
    if (!leftWon && !summoner)
        encountered.fought(COMBAT_ATTACKER, false, escaped);
    if (!rightWon)
        encountered.fought(COMBAT_DEFENDER, false, escaped);
    if (summoner)
        encountered.fought(COMBAT_ATTACKER, leftWon, escaped);
    // What follows a fight can start another one.
    gpCombatManager->winner = iWinner;
    return iWinner;
}

void advManager::SendHeroTownData(type_point point, hero* leftHero, armyGroup* leftArmyGroup, i32 right_player, town* rightTown, hero* rightHero, armyGroup* rightArmyGroup, i32 iSeed, i32 toWhoNetPos, i32 iWinner, bool bRetreatWin, bool bCombatSurrender)
{
    i32 result;
    CCombatInitMsg msg;

    msg.m_point = point;
    msg.m_leftHero = leftHero != NULL;
    msg.m_rightHero = rightHero != NULL;
    msg.m_rightTown = rightTown != NULL;
    msg.m_seed = iSeed;
    msg.m_winner = iWinner;
    msg.m_retreatWin = bRetreatWin;
    msg.m_combatSurrender = bCombatSurrender;
    msg.m_leftOwner = leftHero ? leftHero->playerOwner : NO_PLAYER;
    msg.m_leftGold = leftHero
        ? gpGame->player[leftHero->playerOwner].resources[GOLD] : 0;
    msg.m_rightOwner = right_player;
    // Retail bug: without a defending hero this sends zero gold for the
    // owner of the town, who then sees an empty treasury. The answer after
    // an attack by a computer player also carries the zero. That one goes
    // into the real game, so the gold is lost for good.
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

void advManager::ReceiveHeroTownData(CCombatInitMsg* pCombatInitMsg, i32* iFromWho, type_point& point, hero** leftHero, armyGroup** leftArmyGroup, i32* right_player, town** rightTown, hero** rightHero, armyGroup** rightArmyGroup, i32* iSeed, i8* iWinner, bool* bRetreatWin, bool* bCombatSurrender)
{
    i32 bLeftHero;
    i32 hasRightHero;
    i32 hasRightTown;

    *leftHero = NULL;
    *leftArmyGroup = NULL;
    *rightTown = NULL;
    *rightHero = NULL;
    *rightArmyGroup = NULL;
    *right_player = NO_PLAYER;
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
    i32 leftOwner = pCombatInitMsg->m_leftOwner;
#if HOMM3_FIX_BUGS
    if (leftOwner >= 0)
#else
    if (leftOwner > 0)
#endif
        gpGame->player[leftOwner].resources[GOLD] = pCombatInitMsg->m_leftGold;
    *right_player = pCombatInitMsg->m_rightOwner;
    i32 rightOwner = *right_player;
#if HOMM3_FIX_BUGS
    if (rightOwner >= 0)
#else
    if (rightOwner > 0)
#endif
        gpGame->player[rightOwner].resources[GOLD] = pCombatInitMsg->m_rightGold;

    *leftArmyGroup = new armyGroup;
    **leftArmyGroup = pCombatInitMsg->m_leftArmyGroup;
    *rightArmyGroup = new armyGroup;
    **rightArmyGroup = pCombatInitMsg->m_rightArmyGroup;

    if (hasRightTown) {
        *rightTown = new town;
        **rightTown = pCombatInitMsg->m_town;
    }

    iCombatControlNetPos[COMBAT_ATTACKER] = *iFromWho;
    iCombatControlNetPos[COMBAT_DEFENDER] = gpGame->GetLocalPlayerGamePos();

    if (bLeftHero) {
        *leftHero = new hero;
        **leftHero = pCombatInitMsg->m_leftHeroData;
    }
    if (hasRightHero) {
        *rightHero = new hero;
        **rightHero = pCombatInitMsg->m_rightHeroData;
    }
}

namespace {
// Each hero's movement points before its last step, a save made for the
// current approach, and an early one still waiting in a file of its own
// until the battle really starts (a walk that ends without a battle
// leaves no BATTLE save behind).
std::vector<i32> g_battleSaverMobility;
bool g_battleSaved = false;
bool g_battleSavePending = false;
const char kBattleSaveName[] = "BATTLE";
const char kPendingBattleSaveName[] = "BATTLE.tmp";

hero* LocalTurnHero()
{
    if (gpGame->GetLocalPlayer() != gpCurPlayer || gpCurPlayer->currHero == eHeroNone)
        return NULL;
    return gpGame->GetHero(gpCurPlayer->currHero);
}

// The file a save named BATTLE gets (game::SaveGame).
std::string BattleSaveFile()
{
    char fileName[GAME_PATH_SIZE];
    if (gbInCampaign)
        sprintf(fileName, ".\\GAMES\\%s.CGM", kBattleSaveName);
    else if (gpGame->is_tutorial)
        sprintf(fileName, ".\\GAMES\\%s.TGM", kBattleSaveName);
    else
        sprintf(fileName, ".\\GAMES\\%s.GM%d", kBattleSaveName, giNumHumanPlayers);
    return fileName;
}

// A square whose step starts a battle: a wandering monster's square or
// one it guards, an event with guardians, an enemy garrison with troops
// (garrisons count on the first step only).
bool StartsBattle(type_point square, bool garrisons)
{
    if (!square.is_valid())
        return false;
    if (GetMapExtra(square.x, square.y, square.z) & MAP_EXTRA_MONSTER)
        return true;
    NewmapCell* cell = gpGame->get_cell(square);
    if (cell->type == EVENT) {
        const BlackBoxData& event = gpGame->worldMap.BlackBoxList[cell->event_info.index];
        return event.HasCustomGuardians && event.Guardians.GetNumArmies() > 0;
    }
    if (cell->type == GARRISON && garrisons) {
        const garrison* guarded = gpGame->GetGarrison(cell->extraInfo);
        const i32 local = gpGame->GetLocalPlayerGamePos();
        const i32 owner = guarded->playerOwner;
        return owner != local
            && (owner < 0 || gpGame->sMapHeader.teamInfo[owner]
                                 != gpGame->sMapHeader.teamInfo[local])
            && guarded->garrisonArmy.GetNumArmies() > 0;
    }
    return false;
}

// The Save window goes on proposing the name of the player's own save. (With
// the HD mod it proposes BATTLE after the first battle.)
void SaveBeforeBattle(const char* fileName, bool addSuffix)
{
    const std::string kept = gpGame->cGameFilename;
    gpGame->SaveGame(fileName, addSuffix, true, true, false);
    strcpy(gpGame->cGameFilename, kept.c_str());
}

// Before the step that leads to the battle, kept aside until the battle
// starts.
void SaveEarly()
{
    g_battleSaved = true;
    g_battleSavePending = true;
    SaveBeforeBattle(kPendingBattleSaveName, false);
}

// The early save takes the name BATTLE, over the last battle's save.
void NameEarlySave()
{
    const std::string early = std::string(".\\GAMES\\") + kPendingBattleSaveName;
    FILE* file = platform::openFile(early.c_str(), "rb");
    if (!file)
        return;
    std::string data;
    char part[4096];
    size_t size;
    while ((size = fread(part, 1, sizeof(part), file)) > 0)
        data.append(part, size);
    const bool whole = !ferror(file);
    fclose(file);
    if (whole && platform::writeWholeFile(BattleSaveFile().c_str(), data))
        platform::deleteFile(early.c_str());
}

const i32 kNoMobilitySaved = -1;

i32& SavedMobility(const hero* who)
{
    if (g_battleSaverMobility.size() <= static_cast<u32>(who->id))
        g_battleSaverMobility.resize(who->id + 1, kNoMobilitySaved);
    return g_battleSaverMobility[who->id];
}
}

bool TBattleSaver::Active()
{
    return gHDOptions.active && gHDOptions.hdPlus && gHDOptions.battleSaver;
}

// A route that starts by flying is tested whole at once: its steps
// cross squares the walk tests too late.
void TBattleSaver::WalkOrdered()
{
    if (!Active())
        return;
    g_battleSaved = false;
    g_battleSavePending = false;
    if (!LocalTurnHero() || gpSearchArray->get_path_steps() < 1
        || !gpSearchArray->get_step_cell(0)->flying)
        return;
    for (i32 step = 0; step < gpSearchArray->get_path_steps(); step++) {
        if (StartsBattle(*gpSearchArray->get_step_cell(step), step == 0)) {
            SaveEarly();
            return;
        }
    }
}

void TBattleSaver::StepStarts(hero* who, EMapDirection direction)
{
    if (!Active() || who != LocalTurnHero())
        return;
    SavedMobility(who) = who->currMobility;
    type_point next = who->get_location();
    next.x += normalDirTable[direction].m_x;
    next.y += normalDirTable[direction].m_y;
    if (!g_battleSaved && StartsBattle(next, true))
        SaveEarly();
}

// Saved at once, with the hero still where the spell was cast.
void TBattleSaver::DimensionDoorLands(type_point destination)
{
    if (!Active() || !LocalTurnHero())
        return;
    if (!(GetMapExtra(destination.x, destination.y, destination.z) & MAP_EXTRA_MONSTER))
        return;
    g_battleSaved = true;
    SaveBeforeBattle(kBattleSaveName, true);
}

// An object's battle is saved again when it starts, with the hero on the
// object; garrisons are left to the step that reached them.
void TBattleSaver::ObjectVisited()
{
    hero* who = Active() ? LocalTurnHero() : NULL;
    if (!who)
        return;
    const NewmapCell* cell = gpGame->get_cell(who->get_location());
    if (!cell->is_trigger || cell->type == GARRISON)
        return;
    g_battleSaved = false;
    SavedMobility(who) = who->currMobility;
}

// Without an early save the game is saved now, with the movement points
// from before the hero's last step, and an early save of the same walk is
// out of date. Otherwise the early save waiting aside takes the name
// BATTLE.
void TBattleSaver::BattleStarts()
{
    hero* who = Active() ? LocalTurnHero() : NULL;
    if (!who)
        return;
    if (!g_battleSaved) {
        g_battleSaved = true;
        g_battleSavePending = false;
        const i32 mobility = who->currMobility;
        const i32 saved = SavedMobility(who);
        if (saved >= 0)
            who->currMobility = saved;
        SaveBeforeBattle(kBattleSaveName, true);
        who->currMobility = mobility;
    } else if (g_battleSavePending) {
        g_battleSavePending = false;
        NameEarlySave();
    }
}
