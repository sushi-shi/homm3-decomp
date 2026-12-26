#include "text.h"
#include "va.h"
#include "includes.h"

#include <algorithm>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "seerhut.h"

#include "advmgr.h"
#include "ai_player.h"
#include "creaturetype.h"
#include "game.h"
#include "hero.h"
#include "herospec.h"
#include "kb.h"
#include "quest.h"
#include "map_io.h"
#include "misc.h"
#include "philai.h"
#include "resourcemanager.h"
#include "seerhuttext.h"
#include "terrain.h"
#include "textresource.h"
#include "townmgr.h"
#include "winmgr.h"

// A quest supplies its tests, dialogs and payment. The map object
// tracks visits. Only a seer hut also offers a reward.

// Use the localized conjunction before the last item.
std::string joinTextList(const std::vector<std::string>& items)
{
    int i;
    std::string result;

    for (i = 0; i < items.size(); ++i) {
        if (i > 0) {
            if (i == items.size() - 1)
                result += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                result += ", ";
        }
        result += items[i];
    }

    return result;
}

type_quest::type_quest(bool seerHut)
{
    m_seerHut = seerHut;
    m_textVariant = rand() % kNumQuestTextVariants;
    m_limit = QUEST_NO_DEADLINE;
}

type_quest::~type_quest()
{
}

// Most quests have no price and ignore one or both defeat reports.
int type_quest::AI_cost(int player) const
{
    return 0;
}

// Retail bug: the map editor counts the deadline's days from 0, and turns
// count from 1. A quest ends one day before the day its maker chose, and
// a deadline on the first day is over before anybody can meet it.
bool type_quest::deadline_expired() const
{
    if (m_limit < 0)
        return false;
    return m_limit < gpGame->get_current_turn();
}

void type_quest::complete_quest(hero* currentHero)
{
}

void type_quest::hero_defeated(THeroID heroId, int player)
{
}

void type_quest::monster_defeated(type_point where, int player)
{
}

// A save records the kind of location and text variant. A map
// definition gets both from the constructor. The deadline and the
// three messages follow in the same order in either format.
void type_quest::read(TAbstractFile* file, int version)
{
    m_seerHut = read_uchar(file);
    m_textVariant = read_uchar(file);
    m_limit = read_long(file);
    m_proposalText = read_string32(file);
    m_progressText = read_string32(file);
    m_completionText = read_string32(file);
}

void type_quest::read_definition(TAbstractFile* file)
{
    m_limit = read_long(file);
    m_proposalText = read_string32(file);
    m_progressText = read_string32(file);
    m_completionText = read_string32(file);
}

void type_quest::save(TAbstractFile* file)
{
    write_uchar(file, m_seerHut);
    write_uchar(file, static_cast<unsigned char>(m_textVariant));
    write_long(file, m_limit);
    write_string32(file, m_proposalText);
    write_string32(file, m_progressText);
    write_string32(file, m_completionText);
}

// The deadline is inclusive. Zero days left means the hero can
// still complete the quest this turn.
std::string type_quest::get_deadline_text() const
{
    int days = gpGame->get_current_turn();
    std::string text(" ");
    days = m_limit - days;
    text += format_string(get_text().m_timeLimitFormat.c_str(), days);
    return text;
}

std::string type_quest::get_progress_text() const
{
    if (m_limit < 0)
        return m_progressText;
    return m_progressText + get_deadline_text();
}

std::string type_quest::get_proposal_text() const
{
    if (m_limit < 0)
        return m_proposalText;
    return m_proposalText + get_deadline_text();
}

type_experience_quest::type_experience_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_requiredLevel = 0;
}

std::string type_experience_quest::get_goal_text() const
{
    return format_string("%d",
                         m_requiredLevel);
}

std::string type_experience_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         m_requiredLevel);
}

type_quest_type type_experience_quest::get_type() const
{
    return eQuestAchieveExperienceLevel;
}

bool type_experience_quest::can_complete_quest(const hero* currentHero)
{
    return currentHero->Level >= m_requiredLevel;
}

void type_experience_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, DIALOG_CENTER, RES_EXPERIENCE, m_requiredLevel);
}

void type_experience_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, DIALOG_CENTER, RES_EXPERIENCE, m_requiredLevel);
}

void type_experience_quest::read(TAbstractFile* file, int version)
{
    m_requiredLevel = read_ushort(file);
    type_quest::read(file, version);
}

void type_experience_quest::read_definition(TAbstractFile* file)
{
    m_requiredLevel = read_ulong(file);
    type_quest::read_definition(file);
}

void type_experience_quest::save(TAbstractFile* file)
{
    write_ushort(file, m_requiredLevel);
    type_quest::save(file);
}

void type_experience_quest::update()
{
    const type_quest_text& texts = get_quest_text();
    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              m_requiredLevel);
    if (m_progressText.length() == 0)
        m_progressText = format_string(texts.m_progressFormat.c_str(),
                              m_requiredLevel);
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              m_requiredLevel);
}

type_skill_quest::type_skill_quest(bool seerHut)
    : type_quest(seerHut)
{
    memset(m_requiredSkills, 0, sizeof(m_requiredSkills));
}

std::string type_skill_quest::get_goal_text() const
{
    return get_skill_string(m_requiredSkills);
}

std::string type_skill_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         get_skill_string(m_requiredSkills).c_str());
}

type_quest_type type_skill_quest::get_type() const
{
    return eQuestAchievePrimarySkillLevel;
}

bool type_skill_quest::can_complete_quest(const hero* currentHero)
{
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        if (currentHero->GetPrimarySkill(i) < m_requiredSkills[i])
            return false;
    }
    return true;
}

// A high word of 1 tells the dialog to show the required value
// as an absolute minimum. The usual skill icon shows a bonus.
void type_skill_quest::do_dialog(
    const char* text, const char skills[kNumPrimarySkills])
{
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        if (skills[i] > 0) {
            resource.resource = EGameResource(RES_PRIMARY_SKILL_ATTACK + i);
            resource.qualifier = MAKELONG(skills[i], 1);
            dialogResources.push_back(resource);
        }
    }
    extended_dialog(text, dialogResources);
}

// Show the full minimum for each skill that still falls short.
// A custom progress message replaces the list but keeps the pictures.
void type_skill_quest::do_progress_dialog(const hero* currentHero)
{
    int i;
    char missing[kNumPrimarySkills];
    for (i = 0; i < kNumPrimarySkills; ++i) {
        if (m_requiredSkills[i] > currentHero->GetPrimarySkill(i))
            missing[i] = m_requiredSkills[i];
        else
            missing[i] = 0;
    }

    if (m_progressText.length() > 0) {
        do_dialog(get_progress_text().c_str(), missing);
    } else {
        std::string requirement = get_skill_string(missing);
        std::string text = format_string(
            get_quest_text().m_progressFormat.c_str(), requirement.c_str());
        // Retail bug: this always appends the deadline. A quest
        // without a time limit shows a negative number of days.
        text += get_deadline_text();
        do_dialog(text.c_str(), missing);
    }
}

void type_skill_quest::do_proposal_dialog()
{
    do_dialog(get_proposal_text().c_str(), m_requiredSkills);
}

void type_skill_quest::read(TAbstractFile* file, int version)
{
    file->read(m_requiredSkills, sizeof(m_requiredSkills));
    type_quest::read(file, version);
}

void type_skill_quest::read_definition(TAbstractFile* file)
{
    file->read(m_requiredSkills, sizeof(m_requiredSkills));
    type_quest::read_definition(file);
}

void type_skill_quest::save(TAbstractFile* file)
{
    file->write(m_requiredSkills, sizeof(m_requiredSkills));

    type_quest::save(file);
}

// A positive element selects the skill. Its displayed value comes
// from the original requirement.
std::string type_skill_quest::get_skill_string(
    const char skills[kNumPrimarySkills]) const
{
    int i;
    std::vector<std::string> requirements;
    for (i = 0; i < kNumPrimarySkills; ++i) {
        if (skills[i] > 0)
            requirements.push_back(format_string(
                "%s %i",
                gStatNames[i], m_requiredSkills[i]));
    }
    return joinTextList(requirements);
}

// Progress is filled in at the visit, when the hero's skills are known.
void type_skill_quest::update()
{
    const type_quest_text& texts = get_quest_text();
    std::string requirement = get_skill_string(m_requiredSkills);

    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                                     requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                                       requirement.c_str());
}

type_defeat_hero_quest::type_defeat_hero_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_mapIdentifier = 0;
    m_targetHero = eHeroNone;
    m_satisfiedMask = 0;
}

std::string type_defeat_hero_quest::get_goal_text() const
{
    return gpGame->GetHero(m_targetHero)->name;
}

std::string type_defeat_hero_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         gpGame->GetHero(m_targetHero)->name);
}

type_quest_type type_defeat_hero_quest::get_type() const
{
    return eQuestDefeatHero;
}

bool type_defeat_hero_quest::can_complete_quest(const hero* currentHero)
{
    if (currentHero->playerOwner < 0)
        return false;
    return (m_satisfiedMask & (1 << currentHero->playerOwner)) != 0;
}

void type_defeat_hero_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

void type_defeat_hero_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

void type_defeat_hero_quest::hero_defeated(THeroID heroId, int player)
{
    if (player < 0 || heroId != m_targetHero)
        return;
    m_satisfiedMask |= 1 << player;
}

void type_defeat_hero_quest::read(TAbstractFile* file, int version)
{
    m_targetHero = read_short(file);
    // The last AB save has the mask. Early SoD saves omit it again.
    if (version < SAVE_FORMAT_LAST_AB
        || (version > SAVE_FORMAT_LAST_AB && version < SAVE_FORMAT_DEFEAT_MASK_RESTORED)) {
        m_satisfiedMask = 0;
    } else {
        m_satisfiedMask = read_uchar(file);
    }
    type_quest::read(file, version);
}

// The map names an object. A save identifies the hero directly
// and records which players have defeated that hero.
void type_defeat_hero_quest::read_definition(TAbstractFile* file)
{
    m_mapIdentifier = read_ulong(file);
    type_quest::read_definition(file);
}

void type_defeat_hero_quest::save(TAbstractFile* file)
{
    write_short(file, m_targetHero);
    write_uchar(file, static_cast<unsigned char>(m_satisfiedMask));

    type_quest::save(file);
}

void type_defeat_hero_quest::update()
{
    const type_quest_text& texts = get_quest_text();
    hero* targetHero = NULL;
    m_targetHero = kNumHeroes;
    while (--m_targetHero > eHeroNone) {
        targetHero = gpGame->GetHero(m_targetHero);
        if (targetHero->m_mapIdentifier == m_mapIdentifier)
            break;
    }
    if (m_targetHero != eHeroNone && m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              targetHero->name);
    if (m_targetHero != eHeroNone && m_progressText.length() == 0)
        m_progressText = format_string(texts.m_progressFormat.c_str(),
                              targetHero->name);
    if (m_targetHero != eHeroNone && m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              targetHero->name);
}

type_monster_quest::type_monster_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_defeatedBy = -1;
    m_position.x = -1;
    m_creatureType = eCreatureNone;
}

// Quest descriptions use the plural name even for a single creature.
std::string type_monster_quest::get_goal_text() const
{
    return GetArmyName(m_creatureType);
}

std::string type_monster_quest::get_rollover_text() const
{
    return format_string(
        get_quest_text().m_descriptionFormat.c_str(),
        GetArmyName(m_creatureType));
}

type_quest_type type_monster_quest::get_type() const
{
    return eQuestDefeatMonster;
}

bool type_monster_quest::can_complete_quest(const hero* currentHero)
{
    int owner = currentHero->playerOwner;

    if (owner < 0)
        return false;
    return owner == m_defeatedBy;
}

void type_monster_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, DIALOG_CENTER, RES_MONSTER, m_creatureType);
}

void type_monster_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, DIALOG_CENTER, RES_MONSTER, m_creatureType);
}

void type_monster_quest::monster_defeated(type_point where, int player)
{
    if (m_defeatedBy >= 0)
        return;
    if (where != m_position)
        return;
    m_defeatedBy = player;
}

void type_monster_quest::read(TAbstractFile* file, int version)
{
    file->read(&m_position, sizeof(m_position));
    m_creatureType = read_short(file);
    m_defeatedBy = read_char(file);
    type_quest::read(file, version);
}

void type_monster_quest::read_definition(TAbstractFile* file)
{
    m_mapIdentifier = read_ulong(file);
    type_quest::read_definition(file);
}

void type_monster_quest::save(TAbstractFile* file)
{
    file->write(&m_position, sizeof(m_position));
    write_short(file, m_creatureType);
    write_char(file, m_defeatedBy);

    type_quest::save(file);
}

// Locate the map object before composing the directions. The two
// dividing coordinates on each axis belong to the middle band.
//
//     cDirections       x < W/3     middle    x > 2W/3
//       y < H/3           7 NW       0 N       1 NE
//       middle            6 W        8 center  2 E
//       y > 2H/3          5 SW       4 S       3 SE
//
// W and H are the map dimensions in tiles. Underground coordinates
// use the same grid with a localized suffix.
void type_monster_quest::update()
{
    m_position = gpGame->find_monster(m_mapIdentifier);
    if (m_position.x >= 0) {
        const type_quest_text& texts = get_quest_text();
        NewmapCell* cell = gpGame->get_cell(m_position);
        m_creatureType = cell->objectIndex;
        const char* monsterName = GetArmyName(m_creatureType);

        std::string direction;
        if (m_position.x < MAP_WIDTH / 3) {
            if (m_position.y < MAP_HEIGHT / 3) {
                direction = cDirections[MAP_DIRECTION_NORTHWEST];
            } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
                direction = cDirections[MAP_DIRECTION_SOUTHWEST];
            } else {
                direction = cDirections[MAP_DIRECTION_WEST];
            }
        } else if (m_position.x > (2 * MAP_WIDTH) / 3) {
            if (m_position.y < MAP_HEIGHT / 3) {
                direction = cDirections[MAP_DIRECTION_NORTHEAST];
            } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
                direction = cDirections[MAP_DIRECTION_SOUTHEAST];
            } else {
                direction = cDirections[MAP_DIRECTION_EAST];
            }
        } else {
            if (m_position.y < MAP_HEIGHT / 3) {
                direction = cDirections[MAP_DIRECTION_NORTH];
            } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
                direction = cDirections[MAP_DIRECTION_SOUTH];
            } else {
                direction = cDirections[DIRECTION_TEXT_CENTER];
            }
        }

        if (m_position.z)
            direction += " underground";

        if (m_proposalText.length() == 0)
            m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                                         monsterName, direction.c_str());
        if (m_progressText.length() == 0)
            m_progressText = format_string(texts.m_progressFormat.c_str(),
                                         monsterName, direction.c_str());
        if (m_completionText.length() == 0)
            m_completionText = format_string(texts.m_completionFormat.c_str(),
                                           monsterName, direction.c_str());
    }
}

type_artifact_quest::type_artifact_quest(bool seerHut)
    : type_quest(seerHut)
{
}

int type_artifact_quest::AI_cost(int player) const
{
    int total = 0;

    for (unsigned i = 0; i < m_artifacts.size(); ++i) {
        type_artifact wanted(m_artifacts[i]);

        total += AI_get_value_of_artifact(wanted, player);
    }
    return total;
}

// Convert a single requirement from an old map or save. Reserve the
// artifact so a random placement cannot draw it again.
type_artifact_quest::type_artifact_quest(TArtifact artifact, int textVariant)
    : type_quest(true)
{
    m_artifacts.push_back(artifact);
    m_textVariant = textVariant;
    gpGame->reservedArtifactInfo[artifact] = true;
    update();
}

std::string type_artifact_quest::get_goal_text() const
{
    std::vector<std::string> requirements;
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        requirements.push_back(akArtifactTraits[m_artifacts[i]].m_name);
    return joinTextList(requirements);
}

std::string type_artifact_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         get_goal_text().c_str());
}

type_quest_type type_artifact_quest::get_type() const
{
    return eQuestBringArtifacts;
}

bool type_artifact_quest::can_complete_quest(const hero* currentHero)
{
    if (m_artifacts.size() == 0)
        return false;
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        if (!currentHero->HasArtifact(m_artifacts[i]))
            return false;
    return true;
}

void type_artifact_quest::complete_quest(hero* currentHero)
{
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        currentHero->remove_artifact(m_artifacts[i]);
}

// Show only the artifacts the hero still needs. A custom message
// changes the text and leaves those same pictures in place.
//
// Retail bug: the reminders of the artifact, creature and resource quests
// leave out the time limit that the other quests' reminders have.
void type_artifact_quest::do_progress_dialog(const hero* currentHero)
{
    std::vector<TArtifact> missingArtifacts;
    std::vector<std::string> requirements;
    unsigned i;
    for (i = 0; i < m_artifacts.size(); ++i) {
        if (!currentHero->HasArtifact(m_artifacts[i])) {
            missingArtifacts.push_back(m_artifacts[i]);
            requirements.push_back(akArtifactTraits[m_artifacts[i]].m_name);
        }
    }

    if (m_progressText.length() == 0) {
        std::string textFormat = get_quest_text().m_progressFormat;
        std::string text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
        do_dialog(text.c_str(), missingArtifacts);
    } else {
        do_dialog(m_progressText.c_str(), missingArtifacts);
    }
}

void type_artifact_quest::do_proposal_dialog()
{
    do_dialog(get_proposal_text().c_str(), m_artifacts);
}

void type_artifact_quest::do_dialog(
    const char* text, const std::vector<TArtifact>& artifacts)
{
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    for (unsigned i = 0; i < artifacts.size(); ++i) {
        resource.resource = RES_ARTIFACT;
        resource.qualifier = artifacts[i];
        dialogResources.push_back(resource);
    }
    extended_dialog(text, dialogResources);
}

void type_artifact_quest::read(TAbstractFile* file, int version)
{
    TArtifact artifact;
    int count = read_uchar(file);
    for (int i = 0; i < count; i++) {
        artifact = TArtifact(read_short(file));
        m_artifacts.push_back(artifact);
    }
    type_quest::read(file, version);
}

void type_artifact_quest::read_definition(TAbstractFile* file)
{
    TArtifact artifact;
    int count = read_uchar(file);
    for (int i = 0; i < count; i++) {
        artifact = TArtifact(read_short(file));
        m_artifacts.push_back(artifact);
        gpGame->reservedArtifactInfo[artifact] = true;
    }
    type_quest::read_definition(file);
}

void type_artifact_quest::save(TAbstractFile* file)
{
    write_uchar(file, m_artifacts.size());
    for (unsigned int i = 0; i < m_artifacts.size(); i++)
        write_short(file, m_artifacts[i]);

    type_quest::save(file);
}

void type_artifact_quest::update()
{
    const type_quest_text& texts = get_quest_text();
    std::string requirement;
    requirement = get_goal_text();

    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                                     requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                                       requirement.c_str());
}

type_creature_quest::type_creature_quest(bool seerHut)
    : type_quest(seerHut)
{
}

int type_creature_quest::AI_cost(int player) const
{
    int total = 0;

    for (unsigned i = 0; i < m_types.size(); ++i)
        total += akCreatureTypeTraits[m_types[i]].AI_value * m_counts[i];
    return total;
}

std::string type_creature_quest::get_goal_text() const
{
    std::string requirement;
    std::vector<std::string> requirements;
    for (unsigned i = 0; i < m_types.size(); ++i) {
        requirement = format_string(
            "%d %s",
            m_counts[i], GetArmyName(m_types[i], m_counts[i]));
        requirements.push_back(requirement);
    }
    return joinTextList(requirements);
}

std::string type_creature_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         get_goal_text().c_str());
}

type_quest_type type_creature_quest::get_type() const
{
    return eQuestBringCreatures;
}

bool type_creature_quest::can_complete_quest(const hero* currentHero)
{
    if (m_types.size() == 0)
        return false;
    for (unsigned i = 0; i < m_types.size(); ++i)
        if (currentHero->heroArmy.get_creature_total(m_types[i]) < m_counts[i])
            return false;
    return true;
}

void type_creature_quest::complete_quest(hero* currentHero)
{
    // Take matching stacks in army order. Dismissing a whole stack
    // reduces the count still owed. A larger stack keeps the excess.
    for (unsigned i = 0; i < m_types.size(); ++i) {
        for (int slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
            if (currentHero->heroArmy.armies[slot] != m_types[i])
                continue;
            if (currentHero->heroArmy.numTroops[slot] > m_counts[i]) {
                currentHero->heroArmy.numTroops[slot] -= m_counts[i];
                break;
            }
            m_counts[i] -= currentHero->heroArmy.numTroops[slot];
            currentHero->heroArmy.Dismiss(slot);
        }
    }
}

// Show each shortfall using the full requested amount. The count
// goes in the high word and the creature type in the low word.
void type_creature_quest::do_progress_dialog(const hero* currentHero)
{
    std::string text;
    std::vector<std::string> requirements;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;

    for (unsigned i = 0; i < m_types.size(); ++i) {
        if (currentHero->heroArmy.get_creature_total(m_types[i]) >= m_counts[i])
            continue;
        text = format_string(
            "%d %s",
            m_counts[i], GetArmyName(m_types[i], m_counts[i]));
        requirements.push_back(text);

        resource.resource = RES_MONSTER;
        resource.qualifier = MAKELONG(m_types[i], m_counts[i]);
        dialogResources.push_back(resource);
    }

    if (m_progressText.length() == 0) {
        std::string textFormat = get_quest_text().m_progressFormat;
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = m_progressText;
    }
    extended_dialog(text.c_str(), dialogResources);
}

// Add the deadline before filling the proposal template with the
// names and counts of all requested stacks.
void type_creature_quest::do_proposal_dialog()
{
    std::string text;
    std::vector<std::string> requirements;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;

    for (unsigned i = 0; i < m_types.size(); ++i) {
        text = format_string(
            "%d %s",
            m_counts[i], GetArmyName(m_types[i], m_counts[i]));
        requirements.push_back(text);

        resource.resource = RES_MONSTER;
        resource.qualifier = MAKELONG(m_types[i], m_counts[i]);
        dialogResources.push_back(resource);
    }

    if (m_proposalText.length() == 0) {
        std::string textFormat = get_quest_text().m_proposalFormat;
        if (m_limit >= 0)
            textFormat += get_deadline_text();
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = get_proposal_text();
    }
    extended_dialog(text.c_str(), dialogResources);
}

void type_creature_quest::read(TAbstractFile* file, int version)
{
    int i = read_uchar(file);
    while (i--) {
        int amount;
        TCreatureType creature
            = TCreatureType(read_ushort(file));
        amount = read_ulong(file);
        m_counts.push_back(amount);
        m_types.push_back(creature);
    }
    type_quest::read(file, version);
}

void type_creature_quest::read_definition(TAbstractFile* file)
{
    int i = read_uchar(file);
    while (i--) {
        int amount;
        TCreatureType creature
            = TCreatureType(read_ushort(file));
        amount = read_ushort(file);
        m_counts.push_back(amount);
        m_types.push_back(creature);
    }
    type_quest::read_definition(file);
}

// Maps use two bytes per count. Saves use four.
void type_creature_quest::save(TAbstractFile* file)
{
    write_uchar(file, m_types.size());
    for (unsigned int i = 0; i < m_types.size(); i++) {
        write_ushort(file, m_types[i]);
        write_ulong(file, m_counts[i]);
    }

    type_quest::save(file);
}

void type_creature_quest::update()
{
    if (m_completionText.length() == 0) {
        std::string requirement = get_goal_text();
        std::string text = get_quest_text().m_completionFormat;
        m_completionText = format_string(text.c_str(),
                                       requirement.c_str());
    }
}

type_resource_quest::type_resource_quest(bool seerHut)
    : type_quest(seerHut)
{
    memset(m_resources, 0, sizeof(m_resources));
}

int type_resource_quest::AI_cost(int player) const
{
    return AI_resource_cost(player, m_resources);
}

std::string type_resource_quest::get_goal_text() const
{
    std::vector<std::string> requirements;
    std::string requirement;
    for (int i = 0; i <= GOLD; i++) {
        if (m_resources[i] <= 0)
            continue;
        requirement = format_string(
            "%d %s",
            m_resources[i], gResourceNames[i]);
        requirements.push_back(requirement);
    }
    return joinTextList(requirements);
}

std::string type_resource_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         get_goal_text().c_str());
}

type_quest_type type_resource_quest::get_type() const
{
    return eQuestBringResources;
}

// Check the owner's entire treasury before taking any resources.
bool type_resource_quest::can_complete_quest(const hero* currentHero)
{
    int owner = currentHero->playerOwner;
    if (owner < 0)
        return false;

    long* playerResources = gpGame->player[owner].resources;
    for (int i = 0; i <= GOLD; i++) {
        if (playerResources[i] < m_resources[i])
            return false;
    }
    return true;
}

void type_resource_quest::complete_quest(hero* currentHero)
{
    int owner = currentHero->playerOwner;
    long* playerResource = gpGame->player[owner].resources;
    for (int i = 0; i <= GOLD; i++)
        playerResource[i] -= m_resources[i];
}

void type_resource_quest::do_progress_dialog(const hero* currentHero)
{
    std::vector<std::string> requirements;
    std::string text;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    int i;
    int owner = currentHero->playerOwner;
    long* playerResources = gpGame->player[owner].resources;

    for (i = 0; i <= GOLD; ++i) {
        if (playerResources[i] >= m_resources[i])
            continue;
        text = format_string(
            "%d %s",
            m_resources[i], gResourceNames[i]);
        requirements.push_back(text);

        resource.resource = EGameResource(i);
        resource.qualifier = m_resources[i];
        dialogResources.push_back(resource);
    }

    if (m_progressText.length() == 0) {
        std::string textFormat = get_quest_text().m_progressFormat;
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = m_progressText;
    }
    extended_dialog(text.c_str(), dialogResources);
}

// Retail bug: this shows the bare proposal. The player never learns that
// a resource quest has a time limit.
void type_resource_quest::do_proposal_dialog()
{
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    for (int i = 0; i <= GOLD; ++i) {
        if (m_resources[i] <= 0)
            continue;
        resource.resource = EGameResource(i);
        resource.qualifier = m_resources[i];
        dialogResources.push_back(resource);
    }
    extended_dialog(m_proposalText.c_str(), dialogResources);
}

// The seven four-byte amounts are contiguous and little-endian.
void type_resource_quest::read(TAbstractFile* file, int version)
{
    file->read(m_resources, sizeof(m_resources));
    type_quest::read(file, version);
}

void type_resource_quest::read_definition(TAbstractFile* file)
{
    file->read(m_resources, sizeof(m_resources));
    type_quest::read_definition(file);
}

void type_resource_quest::save(TAbstractFile* file)
{
    file->write(m_resources, sizeof(m_resources));

    type_quest::save(file);
}

void type_resource_quest::update()
{
    std::vector<std::string> requirements;
    std::string requirement;
    int i;
    const type_quest_text& texts = get_quest_text();
    for (i = 0; i <= GOLD; i++) {
        if (m_resources[i] <= 0)
            continue;
        requirement = format_string(
            "%d %s",
            m_resources[i], gResourceNames[i]);
        requirements.push_back(requirement);
    }
    requirement = joinTextList(requirements);
    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              requirement.c_str());
}

type_be_hero_quest::type_be_hero_quest(bool seerHut)
    : type_quest(seerHut), m_requiredHero(eHeroNone)
{
}

bool type_be_hero_quest::can_complete_quest(const hero* currentHero)
{
    return currentHero->id == m_requiredHero;
}

void type_be_hero_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

void type_be_hero_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

std::string type_be_hero_quest::get_goal_text() const
{
    return gpGame->GetHero(m_requiredHero)->name;
}

std::string type_be_hero_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         gpGame->GetHero(m_requiredHero)->name);
}

type_quest_type type_be_hero_quest::get_type() const
{
    return eQuestBeASpecificHero;
}

void type_be_hero_quest::read(TAbstractFile* file, int version)
{
    m_requiredHero = THeroID(read_short(file));
    type_quest::read(file, version);
}

void type_be_hero_quest::read_definition(TAbstractFile* file)
{
    m_requiredHero = THeroID(read_uchar(file));
    type_quest::read_definition(file);
}

void type_be_hero_quest::save(TAbstractFile* file)
{
    write_short(file, m_requiredHero);
    type_quest::save(file);
}

void type_be_hero_quest::update()
{
    hero* requiredHero = gpGame->GetHero(m_requiredHero);
    const type_quest_text& texts = get_quest_text();
    if (m_proposalText.empty())
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              requiredHero->name);
    if (m_progressText.empty())
        m_progressText = format_string(texts.m_progressFormat.c_str(),
                              requiredHero->name);
    if (m_completionText.empty())
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              requiredHero->name);
}

type_belong_to_player_quest::type_belong_to_player_quest(bool seerHut)
    : type_quest(seerHut), m_requiredOwner(0)
{
}

bool type_belong_to_player_quest::can_complete_quest(const hero* currentHero)
{
    return currentHero->playerOwner == m_requiredOwner;
}

void type_belong_to_player_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

void type_belong_to_player_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

std::string type_belong_to_player_quest::get_goal_text() const
{
    return std::string();
}

std::string type_belong_to_player_quest::get_rollover_text() const
{
    std::string requirement = gColors[m_requiredOwner];
    std::transform(requirement.begin(), requirement.end(),
                   requirement.begin(), ::tolower);
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         requirement.c_str());
}

type_quest_type type_belong_to_player_quest::get_type() const
{
    return eQuestBelongToASpecificPlayer;
}

void type_belong_to_player_quest::read(TAbstractFile* file, int version)
{
    m_requiredOwner = read_uchar(file);
    type_quest::read(file, version);
}

void type_belong_to_player_quest::read_definition(TAbstractFile* file)
{
    m_requiredOwner = read_uchar(file);
    type_quest::read_definition(file);
}

void type_belong_to_player_quest::save(TAbstractFile* file)
{
    write_uchar(file, m_requiredOwner);
    type_quest::save(file);
}

void type_belong_to_player_quest::update()
{
    std::string requirement = gColors[m_requiredOwner];
    std::transform(requirement.begin(), requirement.end(),
                   requirement.begin(), ::tolower);
    const type_quest_text& texts = get_quest_text();
    if (m_proposalText.empty())
        m_proposalText = format_string(texts.m_proposalFormat.c_str(),
                              requirement.c_str());
    if (m_progressText.empty())
        m_progressText = format_string(texts.m_progressFormat.c_str(),
                              requirement.c_str());
    if (m_completionText.empty())
        m_completionText = format_string(texts.m_completionFormat.c_str(),
                              requirement.c_str());
}

type_quest_guard::type_quest_guard()
{
    m_quest = NULL;
    playerInfo = 0;
}

// Expiration leaves the guard in place. A first visit can lead
// straight from the proposal to the offer to pass. Declining keeps
// the visit recorded and the quest available.
void type_quest_guard::do_event(hero* currentHero, bool humanPlayer,
                          NewmapCell* eventCell, type_point point)
{
    if (!m_quest)
        return;

    if (m_quest->deadline_expired()) {
        if (humanPlayer) {
            NormalDialog(m_quest->get_text().m_emptyText.c_str(), NORMAL_DIALOG_DEFAULT);
        }
        return;
    }

    if (humanPlayer) {
        if (!PlayerHasInfo(currentHero->playerOwner))
            m_quest->do_proposal_dialog();
        else if (!m_quest->can_complete_quest(currentHero))
            m_quest->do_progress_dialog(currentHero);
    }

    playerInfo |= 1 << giCurPlayer;
    if (m_quest->can_complete_quest(currentHero)) {
        if (humanPlayer) {
            NormalDialog(m_quest->get_completion_text().c_str(), NORMAL_DIALOG_YESNO);
            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT
                && gpWindowManager->dialogReturn != DIALOG_RETURN_CHOICE_1)
                return;
        }

        m_quest->complete_quest(currentHero);
        gpAdvManager->EraseAndFizzle(eventCell, point, advManager::FIZZLE_SOUND_PICKUP);
        m_quest = NULL;
    }
}

std::string type_quest_guard::get_log_text() const
{
    return format_string(
        m_quest->get_quest_text().m_questLogFormat.c_str(),
        m_quest->get_goal_text().c_str());
}

std::string type_quest_guard::get_right_click_text(int player) const
{
    std::string text;
    text = gQuickViewText[QUEST_GUARD];

    if (has_quest(player)) {
        text += "\n\n";
        text += m_quest->get_rollover_text();
    }

    return text;
}

std::string type_quest_guard::get_rollover_text(int player) const
{
    std::string text;
    text = gQuickViewText[QUEST_GUARD];

    if (has_quest(player)) {
        text += " ";
        text += m_quest->get_rollover_text();
    }

    return text;
}

type_quest* createQuest(int questType, bool seerHut)
{
    switch (questType) {
    case eQuestAchieveExperienceLevel:
        return new type_experience_quest(seerHut);
    case eQuestAchievePrimarySkillLevel:
        return new type_skill_quest(seerHut);
    case eQuestDefeatHero:
        return new type_defeat_hero_quest(seerHut);
    case eQuestDefeatMonster:
        return new type_monster_quest(seerHut);
    case eQuestBringArtifacts:
        return new type_artifact_quest(seerHut);
    case eQuestBringCreatures:
        return new type_creature_quest(seerHut);
    case eQuestBringResources:
        return new type_resource_quest(seerHut);
    case eQuestBeASpecificHero:
        return new type_be_hero_quest(seerHut);
    case eQuestBelongToASpecificPlayer:
        return new type_belong_to_player_quest(seerHut);
    }
    return NULL;
}

// A saved guard adds one visited-player mask after its quest.
// Even an empty guard has that byte.
void type_quest_guard::load(TAbstractFile* infile, int saveVersion)
{
    int questType = read_uchar(infile);
    m_quest = createQuest(questType, false);
    if (m_quest)
        m_quest->read(infile, saveVersion);
    playerInfo = read_uchar(infile);
}

void type_quest_guard::read_definition(TAbstractFile* infile)
{
    int questType = read_uchar(infile);
    m_quest = createQuest(questType, false);
    if (m_quest)
        m_quest->read_definition(infile);
}

void type_quest_guard::save(TAbstractFile* outfile)
{
    if (!m_quest) {
        write_uchar(outfile, eQuestNone);
    } else {
        write_uchar(outfile, m_quest->get_type());
        m_quest->save(outfile);
    }

    write_uchar(outfile, playerInfo);
}

TSeerHut::TSeerHut()
{
    m_reward.RewardType = eRewardNone;
    m_quest = NULL;
    playerInfo = 0;
    NameIndex = 0;
    CompletedByPlayer = 0;
}

// An unexplored hut has some value even if it turns out to be empty.
// After the first visit only a payable quest can have value.
int TSeerHut::get_AI_value(const hero* currentHero) const
{
    int value = m_reward.get_AI_value(currentHero);

    if (!PlayerHasInfo(currentHero->playerOwner))
        return ::max(value, 20);

    if (!m_quest || m_quest->deadline_expired())
        return 0;
    if (!m_quest->can_complete_quest(currentHero))
        return 0;
    return value - m_quest->AI_cost(currentHero->playerOwner);
}

// Empty and expired huts both record the visit. A human can accept
// or decline a reward. The AI compares the reward with the price
// after marking the hut visited, so the exploration bonus is gone.
void TSeerHut::do_event(hero* current_hero, bool human_player)
{
    if (!m_quest || m_quest->deadline_expired()) {
        playerInfo |= 1 << giCurPlayer;
        if (!human_player)
            return;

        std::string text;
        int textIndex = rand() % kNumQuestTextVariants;
        text = format_string(
            g_seerHutQuestText[textIndex].m_emptyText.c_str(),
            GetName());
        NormalDialog(text.c_str(), NORMAL_DIALOG_DEFAULT);
    } else {
        if (human_player) {
            if (!PlayerHasInfo(giCurPlayer))
                m_quest->do_proposal_dialog();
            else if (!m_quest->can_complete_quest(current_hero))
                m_quest->do_progress_dialog(current_hero);
        }

        playerInfo |= 1 << giCurPlayer;
        if (m_quest->can_complete_quest(current_hero)) {
            if (human_player) {
                NormalDialog(m_quest->get_completion_text().c_str(),
                             NORMAL_DIALOG_YESNO, DIALOG_CENTER, DIALOG_CENTER,
                             m_reward.GetRewardType(), m_reward.GetRewardExtra(current_hero));

                if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT
                    && gpWindowManager->dialogReturn
                           != DIALOG_RETURN_CHOICE_1)
                    return;
            } else if (get_AI_value(current_hero) <= 0)
                return;

            // Payment is final. A full backpack or an unlearnable
            // spell can prevent the hero from receiving the reward.
            m_quest->complete_quest(current_hero);
            m_reward.GiveReward(current_hero, human_player);
            m_quest = NULL;
            return;
        }
    }
}

int TSeerData::get_AI_value(const hero* currentHero) const
{
    switch (RewardType) {
    case eRewardExperience:
        return static_cast<int>(ExperienceBonus
            * currentHero->turnExperienceToRVRatio);

    case eRewardMana:
        return currentHero->get_value_of_knowledge() * ManaBonus / 20;

    case eRewardMorale:
        return currentHero->get_value_of_morale(MoraleBonus);

    case eRewardLuck:
        // Retail bug: the luck value is discarded and the arm falls
        // through, so a luck reward is priced as a resource reward.
        currentHero->get_value_of_luck(LuckBonus);
        // fall through

    case eRewardResource:
        return static_cast<int>(currentHero->get_player()
                ->ai.resource_value[ResourceReward.resType]
            * ResourceReward.resQty);

    case eRewardPrimarySkill:
        switch (PrimarySkillReward.skillType) {
        case ePriSkillAttack:
        case ePriSkillDefense:
            return static_cast<int>(currentHero->GetExperienceIncrement()
                * currentHero->turnExperienceToRVRatio
                * PrimarySkillReward.bonus);
        case ePriSkillPower:
            return currentHero->get_value_of_power()
                * PrimarySkillReward.bonus;
        case ePriSkillKnowledge:
            return currentHero->get_value_of_knowledge()
                * PrimarySkillReward.bonus;
        }
        break;

    case eRewardSecondarySkill:
        return currentHero->get_value_of_skill(
            SecondarySkillReward.type, SecondarySkillReward.level);

    case eRewardArtifact: {
        if (currentHero->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
            return 0;
        return AI_get_value_of_artifact(
            type_artifact(ArtifactReward), currentHero->playerOwner);
    }

    case eRewardSpell:
        return currentHero->get_value_of_spell(SpellReward);

    case eRewardCreature:
        return akCreatureTypeTraits[CreatureReward.Creature].AI_value
            * CreatureReward.numTroops;
    }
    return 0;
}

void TSeerData::GiveReward(hero* current_hero, bool human_player)
{
    switch (RewardType) {
    case eRewardExperience:
        current_hero->GiveExperience(static_cast<int>(
            ExperienceBonus * current_hero->GetExperienceBonusFactor()));
        break;

    case eRewardMana:
    {
        int amount;
        // Retail bug: a hero who already has more than 999 spell points is
        // set back to 999.
        if (ManaBonus + current_hero->mana > REWARD_MANA_CAP)
            amount = REWARD_MANA_CAP - current_hero->mana;
        // Retail bug: a reward that would take the mana below zero adds the
        // hero's mana instead of subtracting it, doubling it. The map editor
        // only allows 1 to 999, so this needs a map made with another tool.
        else if (ManaBonus + current_hero->mana < 0)
            amount = current_hero->mana;
        else
            amount = ManaBonus;
        current_hero->mana += amount;
        break;
    }

    case eRewardMorale:
        current_hero->moraleBonus += MoraleBonus;
        break;

    case eRewardLuck:
        current_hero->luckBonus += LuckBonus;
        break;

    case eRewardResource:
        current_hero->GiveResource(ResourceReward.resType,
                                   ResourceReward.resQty);
        break;

    case eRewardPrimarySkill:
        current_hero->AdjustPrimarySkill(PrimarySkillReward.skillType,
                                         PrimarySkillReward.bonus);
        break;

    case eRewardSecondarySkill:
    {
        TSecondarySkill skill = SecondarySkillReward.type;
        TSkillMastery level = SecondarySkillReward.level;
        // Teach a new skill if a slot is free. For an existing skill,
        // grant only enough levels to reach the promised mastery.
        if (current_hero->SSLevel[skill] == eMasteryNone
            && current_hero->numSSs < kNumSecSkillsPerHero)
            current_hero->GiveSS(skill, level);
        else if (current_hero->SSLevel[skill] > eMasteryNone
                 && current_hero->SSLevel[skill] < level)
            current_hero->GiveSS(skill, level - current_hero->SSLevel[skill]);
        break;
    }

    case eRewardArtifact:
        if (current_hero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact;
            artifact.type = ArtifactReward;
            current_hero->GiveArtifact(artifact);
            if (!human_player)
                AI_equip_artifacts(current_hero);
        }
        break;

    case eRewardSpell:
        if (current_hero->IsWieldingArtifact(eArtifactSpellbook)
            && akSpellTraits[SpellReward].m_level
                <= current_hero->SSLevel[eSecSkillWisdom]
                    + MAX_SPELL_LEVEL_WITHOUT_WISDOM
            && !current_hero->is_in_spellbook(SpellReward))
            current_hero->AddSpell(SpellReward);
        break;

    case eRewardCreature:
        if (!current_hero->heroArmy.Add(CreatureReward.Creature,
                                        CreatureReward.numTroops)) {
            if (human_player) {
                do_monster_join_dialog(current_hero,
                    CreatureReward.Creature,
                    CreatureReward.numTroops);
            } else {
                AI_join_decision(current_hero,
                    CreatureReward.Creature,
                    CreatureReward.numTroops);
            }
        }
        break;
    }
}

int TSeerData::GetRewardExtra(const hero* this_hero)
{
    switch (RewardType) {
    case eRewardExperience:
        return static_cast<int>(
            ExperienceBonus * this_hero->GetExperienceBonusFactor());
    case eRewardMana:
        return ManaBonus;
    case eRewardMorale:
        return MoraleBonus;
    case eRewardLuck:
        return LuckBonus;
    case eRewardResource:
        return ResourceReward.resQty;
    case eRewardPrimarySkill:
        return PrimarySkillReward.bonus;
    case eRewardSecondarySkill:
        return (SecondarySkillReward.type + 1) * kNumMasteries
            + SecondarySkillReward.level - 1;
    case eRewardArtifact:
        return ArtifactReward;
    case eRewardSpell:
        return SpellReward;
    case eRewardCreature:
        return MAKELONG(CreatureReward.Creature, CreatureReward.numTroops);
    default:
        return -1;
    }
}

EGameResource TSeerData::GetRewardType()
{
    switch (RewardType) {
    case eRewardExperience:
        return RES_EXPERIENCE;
    case eRewardMana:
        return RES_MANA;
    case eRewardMorale:
        return RES_GOOD_MORALE;
    case eRewardLuck:
        return RES_GOOD_LUCK;
    case eRewardResource:
        return ResourceReward.resType;
    case eRewardPrimarySkill:
        switch (PrimarySkillReward.skillType) {
        case ePriSkillAttack:
            return RES_PRIMARY_SKILL_ATTACK;
        case ePriSkillDefense:
            return RES_PRIMARY_SKILL_DEFENSE;
        case ePriSkillPower:
            return RES_PRIMARY_SKILL_POWER;
        case ePriSkillKnowledge:
            return RES_PRIMARY_SKILL_KNOWLEDGE;
        default:
            return const_no_resource;
        }
    case eRewardSecondarySkill:
        return RES_SECONDARY_SKILL;
    case eRewardArtifact:
        return RES_ARTIFACT;
    case eRewardSpell:
        return RES_SPELL;
    case eRewardCreature:
        return RES_MONSTER;
    default:
        return const_no_resource;
    }
}

void TSeerHut::save(TAbstractFile* outfile)
{
    if (!m_quest) {
        write_char(outfile, eQuestNone);
    } else {
        write_char(outfile, m_quest->get_type());
        m_quest->save(outfile);
    }

    outfile->write(&m_reward, sizeof(m_reward));

    write_uchar(outfile, CompletedByPlayer);
    write_uchar(outfile, playerInfo);
    write_uchar(outfile, NameIndex);
}

std::string TSeerHut::get_log_text() const
{
    std::string logFormat =
        m_quest->get_quest_text().m_questLogFormat;
    return format_string(
        logFormat.c_str(),
        m_quest->get_goal_text().c_str(),
        GetName());
}

// Before the first visit both views show just the type of location.
// Afterward the name remains visible even if the quest is complete.
std::string TSeerHut::get_rollover_text(int player) const
{
    if (!PlayerHasInfo(static_cast<unsigned char>(player)))
        return gQuickViewText[SEER];

    std::string text;
    text = format_string(
        (*GameText)[GENERAL_TEXT_SEER_HUT_NAME_FORMAT],
        GetName());

    if (m_quest) {
        text += " ";
        text += m_quest->get_rollover_text();
    }

    return text;
}

std::string TSeerHut::get_right_click_text(int player) const
{
    if (!PlayerHasInfo(static_cast<unsigned char>(player)))
        return gQuickViewText[SEER];

    std::string text;
    text = format_string(
        (*GameText)[GENERAL_TEXT_SEER_HUT_NAME_FORMAT],
        GetName());

    if (m_quest) {
        text += "\n\n";
        text += m_quest->get_rollover_text();
    }

    return text;
}

type_quest* read_quest_definition(TAbstractFile* infile, bool seerHut)
{
    type_quest* quest;
    int questType = read_uchar(infile);
    quest = createQuest(questType, seerHut);
    if (quest)
        quest->read_definition(infile);
    return quest;
}

// Restoration of Erathia stores a single artifact requirement.
// Later maps use the same tagged quests as guards. The reward
// follows either form and ends with two reserved bytes.
//
// Artifact and creature reward IDs occupy one unsigned byte in
// Restoration of Erathia and a signed short in later formats.
void TSeerHut::read_definition(TAbstractFile* infile)
{
    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        // The requirement byte is signed. A value of -1 means no quest.
        int artifact;
        int textVariant = rand() % kNumQuestTextVariants;
        artifact = read_char(infile);
        if (artifact == eArtifactNone) {
            m_quest = NULL;
        } else {
            m_quest = new type_artifact_quest(
                static_cast<TArtifact>(artifact), textVariant);
        }
    } else {
        m_quest = read_quest_definition(infile, true);
    }

    CompletedByPlayer = 0;
    m_reward.RewardType =
        static_cast<TSeerRewardType>(read_uchar(infile));

    switch (m_reward.RewardType) {
    case eRewardExperience:
        m_reward.ExperienceBonus = read_long(infile);
        break;

    case eRewardMana:
        m_reward.ManaBonus = read_long(infile);
        break;

    case eRewardMorale:
        m_reward.MoraleBonus = read_char(infile);
        break;

    case eRewardLuck:
        m_reward.LuckBonus = read_char(infile);
        break;

    case eRewardResource:
        m_reward.ResourceReward.resType =
            static_cast<EGameResource>(read_char(infile));
        m_reward.ResourceReward.resQty = read_long(infile);
        break;

    case eRewardPrimarySkill:
        m_reward.PrimarySkillReward.skillType =
            static_cast<TPrimarySkill>(read_char(infile));
        m_reward.PrimarySkillReward.bonus = read_char(infile);
        break;

    case eRewardSecondarySkill:
        m_reward.SecondarySkillReward.type =
            static_cast<TSecondarySkill>(read_char(infile));
        m_reward.SecondarySkillReward.level =
            static_cast<TSkillMastery>(read_char(infile));
        break;

    case eRewardArtifact:
        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_reward.ArtifactReward =
                static_cast<TArtifact>(read_uchar(infile));
        } else {
            m_reward.ArtifactReward =
                static_cast<TArtifact>(read_short(infile));
        }
        break;

    case eRewardSpell:
        m_reward.SpellReward =
            static_cast<SpellID>(read_uchar(infile));
        break;

    case eRewardCreature:
        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_reward.CreatureReward.Creature =
                static_cast<TCreatureType>(read_uchar(infile));
        } else {
            m_reward.CreatureReward.Creature =
                static_cast<TCreatureType>(read_short(infile));
        }
        m_reward.CreatureReward.numTroops = read_ushort(infile);
        break;
    }

    read_short(infile);  // reserved bytes

    // Pick an unused name by its rank among the remaining entries.
    // The editor and map generator allow 48 huts. The standard
    // table supplies 48 names. No fallback handles an exhausted list.
    unsigned int i;
    std::vector<bool> nameAvailable(g_seerHutNameList.size());
    for (i = 0; i < nameAvailable.size(); ++i)
        nameAvailable[i] = true;

    for (i = 0; i < gpGame->worldMap.SeerHutList.size(); ++i)
        nameAvailable[gpGame->worldMap.SeerHutList[i].NameIndex] = false;

    int pick = rand()
        % (nameAvailable.size() - gpGame->worldMap.SeerHutList.size());
    for (i = 0; i < nameAvailable.size(); ++i) {
        if (nameAvailable[i]) {
            if (--pick < 0)
                break;
        }
    }
    NameIndex = i;
}

// The old save held one artifact and six flags or indices. Convert
// an unfinished request into an artifact quest. New saves keep three
// of the trailing bytes and can describe any quest.
//
//   save version   requirement             reward       final bytes
//   before 28      artifact ID (4 bytes)    12 bytes     C B V G T N
//   28 onward      tag + optional quest     12 bytes       B V     N
//
// C = completed, B = completed by, V = visits, G = given quest,
// T = text variant, N = name index. Each letter is one byte.
// Modern quests store their own text variant.
void TSeerHut::load(TAbstractFile* infile, int saveVersion)
{
    if (saveVersion < SAVE_FORMAT_EXTENDED_AB) {
        TArtifact questArtifact;
        infile->read(&questArtifact, sizeof(questArtifact));
        infile->read(&m_reward, sizeof(m_reward));
        bool questCompleted = read_uchar(infile) != 0;
        CompletedByPlayer = read_uchar(infile);
        playerInfo = read_uchar(infile);
        read_uchar(infile);
        int textVariant = read_uchar(infile);
        NameIndex = read_uchar(infile);
        if (questCompleted || questArtifact == eArtifactNone)
            m_quest = NULL;
        else
            m_quest = new type_artifact_quest(questArtifact, textVariant);
    } else {
        int questType = read_uchar(infile);
        m_quest = createQuest(questType, true);
        if (m_quest)
            m_quest->read(infile, saveVersion);
        infile->read(&m_reward, sizeof(m_reward));
        CompletedByPlayer = read_uchar(infile);
        playerInfo = read_uchar(infile);
        NameIndex = read_uchar(infile);
    }
}
