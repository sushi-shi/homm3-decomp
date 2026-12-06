#include "text.h"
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
#include "resourcemanager.h"
#include "seerhuttext.h"
#include "terrain.h"
#include "textresource.h"
#include "winmgr.h"

void AI_equip_artifacts(hero* currentHero);
void AI_join_decision(hero* current_hero, TCreatureType creature, short amount);
void do_monster_join_dialog(hero* currentHero, TCreatureType creature,
                            int amount);

// In the old TSeerHut, one artifact and text-row byte drive
// progress/proposal, acceptance/refusal and immediate-reward prompts.
// Complete doSeerEvent0x573670 loads the quest pointer and invokes its
// virtual slots 5/4 for proposal/progress. The hut marks visits before
// checking satisfaction, then uses one completion offer; declining it
// returns, without the old separate refusal/acceptance dialogs. Thus
// DoAlreadyHaveProposalDialog and the two acknowledgement helpers belong to
// the retired single-artifact interaction, not missing wrappers.

// Slot 2 is the "does this hero satisfy the quest" predicate, and the bodies
// here name their own classes: the experience quest compares the short at
// hero+0x55 (hero::level), the be-hero quest the dword at hero+0x1a
// (hero::id), and the belong-to-player quest the signed byte at hero+0x22
// (hero::owner) - three different widths at three fields hero.h already
// names, each matching its class. Slot 8 is the type discriminator, a bare
// constant.

// Slots 11 and 12 are the two deserializers, and they come as a family: each
// leaf reads its own payload through TAbstractFile slot 1 and then chains to
// the base body. The two differ by encoding width at every class that has
// both - be-hero reads a short in slot 11 and a byte in slot 12, the
// experience quest a short and a dword - which is what fixes slot 11 as the
// savegame reader (it also carries the format version) and slot 12 as the
// h3m reader.

// Declared here rather than pulled in from a header - seerhut.cpp is its
// only consumer in this tree.
int AI_resource_cost(long player, const int* costs);

type_quest* createQuest(int questType, bool seerHut);

std::string format_string(const char* format, ...);

// The seven localized resource names come from the ai_player.h declaration.
// src/Game/text.cpp owns DATA and the spare eighth pointer.

// cDirections holds the nine compass phrases describing a quest monster's
// map region, in clockwise order: north, north-east, east, south-east,
// south, south-west, west, north-west, then centre.

// Two `+=` statements in an if/else; the return is the ordinary copy
// construction of the accumulator.
std::string joinTextList(const std::vector<std::string>& items)
{
    std::string result;

    for (int i = 0; i < items.size(); ++i) {
        if (i > 0) {
            if (i == items.size() - 1)
                result += GameText->GetText(GENERAL_TEXT_LIST_AND);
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
    m_textVariant = rand() % 3;
    m_limit = -1;
}

// The common virtual base destructor.
type_quest::~type_quest()
{
}

bool type_quest::hasExpired() const
{
    if (m_limit < 0)
        return false;
    return m_limit < gpGame->get_current_turn();
}

// The short-lived form also recycles the incoming argument slot for the row
// and deadline.
void type_quest::load(TAbstractFile* file, int version)
{
    m_seerHut = readValue<unsigned char>(file);
    m_textVariant = readValue<unsigned char>(file);
    m_limit = readLittleEndianValue<int>(file);
    m_proposalText = readLengthPrefixedString(file);
    m_progressText = readLengthPrefixedString(file);
    m_completionText = readLengthPrefixedString(file);
    static_cast<void>(m_completionText.length() <= m_completionText.size());
}

// Slot 12's base body: the h3m form. Same three strings, but only the deadline
// ahead of them - the selector and the table row are savegame-only, which is
// the split quest.h records between the two loaders.
void type_quest::loadFromMap(TAbstractFile* file)
{
    m_limit = readLittleEndianValue<int>(file);
    m_proposalText = readLengthPrefixedString(file);
    m_progressText = readLengthPrefixedString(file);
    m_completionText = readLengthPrefixedString(file);
    static_cast<void>(m_completionText.length() <= m_completionText.size());
}

void type_quest::save(TAbstractFile* file)
{
    writeValue<unsigned char>(file, m_seerHut);
    writeValue<unsigned char>(file, static_cast<unsigned char>(m_textVariant));
    writeLittleEndianCopy<int>(file, m_limit);
    writeText(file, m_proposalText);
    writeText(file, m_progressText);
    writeText(file, m_completionText);
}

// The base dialog getters append this deadline suffix.
std::string type_quest::getTimeLimitText()
{
    int days = gpGame->get_current_turn();
    std::string text(" ");
    int remainingDays = m_limit - days;
    const TSeerHutTextColumn* row = getTextColumn();
    text += format_string(row->m_completion.c_str(), remainingDays);
    return text;
}

std::string type_quest::getProgressDialogText()
{
    if (m_limit < 0)
        return m_progressText;
    return m_progressText + getTimeLimitText();
}

std::string type_quest::getProposalDialogText()
{
    if (m_limit < 0)
        return m_proposalText;
    return m_proposalText + getTimeLimitText();
}

type_experience_quest::type_experience_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_requiredLevel = 0;
}

std::string type_experience_quest::getRequirementText()
{
    return format_string("%d",
                         m_requiredLevel);
}

// All nine description getters use the fourth string in the selected quest
// text group directly (m_text3).
std::string type_experience_quest::getQuestDescription()
{
    return format_string(questTexts().m_text3.c_str(),
                         m_requiredLevel);
}

bool type_experience_quest::isSatisfied(hero* currentHero)
{
    return currentHero->Level >= m_requiredLevel;
}

void type_experience_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, RES_EXPERIENCE,
                 m_requiredLevel, -1, 0, -1, 0, -1, 0);
}

void type_experience_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, RES_EXPERIENCE,
                 m_requiredLevel, -1, 0, -1, 0, -1, 0);
}

void type_experience_quest::load(TAbstractFile* file, int version)
{
    unsigned short level;

    file->read(&level, sizeof(level));
    m_requiredLevel = level;
    type_quest::load(file, version);
}

void type_experience_quest::save(TAbstractFile* file)
{
    short level = m_requiredLevel;
    file->write(&level, sizeof(level));

    type_quest::save(file);
}

void type_experience_quest::setDefaultText()
{
    const TSeerHutQuestText& texts = questTexts();
    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_text0.c_str(),
                              m_requiredLevel);
    if (m_progressText.length() == 0)
        m_progressText = format_string(texts.m_text1.c_str(),
                              m_requiredLevel);
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_text2.c_str(),
                              m_requiredLevel);
}

type_skill_quest::type_skill_quest(bool seerHut)
    : type_quest(seerHut)
{
    memset(m_requiredSkills, 0, sizeof(m_requiredSkills));
}

std::string type_skill_quest::getRequirementText()
{
    return skillRequirementText(m_requiredSkills);
}

std::string type_skill_quest::getQuestDescription()
{
    return format_string(questTexts().m_text3.c_str(),
                         skillRequirementText(m_requiredSkills).c_str());
}

bool type_skill_quest::isSatisfied(hero* currentHero)
{
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        int have = currentHero->GetPrimarySkill(i);
        if (have < m_requiredSkills[i])
            return false;
    }
    return true;
}

void type_skill_quest::showSkillRequirementsDialog(
    const char* text, const signed char* skills)
{
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        if (skills[i] > 0) {
            resource.resource = 0x1f + i;
            resource.qualifier = 0x10000
                | static_cast<unsigned short>(skills[i]);
            dialogResources.push_back(resource);
        }
    }
    extended_dialog(text, dialogResources, -1, -1, 0);
}

// Slot 4 reports only the primary-skill requirements the visiting hero still
// lacks. A custom progress line takes the direct path.
// - The comparison reads GetPrimarySkill(i) directly.
// - The default template is the group's second string, read through
//   questTexts() as the description getters read the fourth.
void type_skill_quest::doProgressDialog(hero* currentHero)
{
    signed char missing[kNumPrimarySkills];
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        if (m_requiredSkills[i] > currentHero->GetPrimarySkill(i))
            missing[i] = m_requiredSkills[i];
        else
            missing[i] = 0;
    }

    if (m_progressText.length() > 0) {
        // Windows consumes the returned string directly.
        showSkillRequirementsDialog(getProgressDialogText().c_str(), missing);
    } else {
        std::string requirement = skillRequirementText(missing);
        std::string text = format_string(
            questTexts().m_text1.c_str(), requirement.c_str());
        text += getTimeLimitText();
        showSkillRequirementsDialog(text.c_str(), missing);
    }
}

// Slot 5 presents one primary-skill picture for every positive requirement.
// The picture class advances from 0x1f with the skill index, while the
// qualifier packs the displayed value below a high-word one.
void type_skill_quest::doProposalDialog()
{
    showSkillRequirementsDialog(
        getProposalDialogText().c_str(), m_requiredSkills);
}

void type_skill_quest::load(TAbstractFile* file, int version)
{
    file->read(m_requiredSkills, sizeof(m_requiredSkills));
    type_quest::load(file, version);
}

void type_skill_quest::loadFromMap(TAbstractFile* file)
{
    file->read(m_requiredSkills, sizeof(m_requiredSkills));
    type_quest::loadFromMap(file);
}

void type_skill_quest::save(TAbstractFile* file)
{
    file->write(m_requiredSkills, sizeof(m_requiredSkills));

    type_quest::save(file);
}

// The single push_back is the unbraced body of its test. Its own bytes are
// the same either way; its two callers below decide. This brace state is
// decided by those callers' decisions, not by a scope record. The loop's own
// braces are not decided by either caller.
std::string type_skill_quest::skillRequirementText(
    const signed char (&skills)[4])
{
    std::vector<std::string> requirements;
    for (int i = 0; i < kNumPrimarySkills; ++i) {
        if (skills[i] > 0)
            requirements.push_back(format_string(
                "%s %i",
                gStatNames[i], m_requiredSkills[i]));
    }
    return joinTextList(requirements);
}

// The requirement list is built once and both assignments are plain
// operator= statements, as in the other quests.
void type_skill_quest::setDefaultText()
{
    const TSeerHutQuestText& texts = questTexts();
    std::string requirement = skillRequirementText(m_requiredSkills);

    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_text0.c_str(),
                                     requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_text2.c_str(),
                                       requirement.c_str());
}

type_defeat_hero_quest::type_defeat_hero_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_mapHero = 0;
    m_defeatedHero = -1;
    m_satisfiedMask = 0;
}

std::string type_defeat_hero_quest::getRequirementText()
{
    return gpGame->GetHero(m_defeatedHero)->name;
}

std::string type_defeat_hero_quest::getQuestDescription()
{
    return format_string(questTexts().m_text3.c_str(),
                         gpGame->GetHero(m_defeatedHero)->name);
}

int type_defeat_hero_quest::questType()
{
    return 3;
}

bool type_defeat_hero_quest::isSatisfied(hero* currentHero)
{
    if (currentHero->playerOwner < 0)
        return false;
    return (m_satisfiedMask & (1 << currentHero->playerOwner)) != 0;
}

void type_defeat_hero_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

void type_defeat_hero_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

void type_defeat_hero_quest::notifyHeroDefeated(int heroId, int player)
{
    if (player >= 0 && heroId == m_defeatedHero)
        m_satisfiedMask |= 1 << player;
}

void type_defeat_hero_quest::load(TAbstractFile* file, int version)
{
    m_defeatedHero = readValue<short>(file);
    if (version < 30 || (version > 30 && version < 36)) {
        m_satisfiedMask = 0;
    } else {
        unsigned char mask;

        file->read(&mask, sizeof(mask));
        m_satisfiedMask = mask;
    }
    type_quest::load(file, version);
}

void type_defeat_hero_quest::loadFromMap(TAbstractFile* file)
{
    int mapHero;

    file->read(&mapHero, sizeof(mapHero));
    m_mapHero = mapHero;
    type_quest::loadFromMap(file);
}

void type_defeat_hero_quest::save(TAbstractFile* file)
{
    short id = m_defeatedHero;
    file->write(&id, sizeof(id));
    writeValue<unsigned char>(file, static_cast<unsigned char>(m_satisfiedMask));

    type_quest::save(file);
}

void type_defeat_hero_quest::setDefaultText()
{
    const TSeerHutQuestText& texts = questTexts();
    hero* defeatedHero;
    for (m_defeatedHero = kNumHeroes - 1; m_defeatedHero > -1;
         --m_defeatedHero) {
        defeatedHero = gpGame->GetHero(m_defeatedHero);
        if (defeatedHero->m_order == m_mapHero)
            break;
    }
    if (m_defeatedHero != -1 && m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_text0.c_str(),
                              defeatedHero->name);
    if (m_defeatedHero != -1 && m_progressText.length() == 0)
        m_progressText = format_string(texts.m_text1.c_str(),
                              defeatedHero->name);
    if (m_defeatedHero != -1 && m_completionText.length() == 0)
        m_completionText = format_string(texts.m_text2.c_str(),
                              defeatedHero->name);
}

type_monster_quest::type_monster_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_defeatedBy = -1;
    m_position.x = -1;
    m_monsterId = -1;
}

// Both quest text operations use the GetArmyName with a plural count.
std::string type_monster_quest::getRequirementText()
{
    return GetArmyName(m_monsterId, 2);
}

std::string type_monster_quest::getQuestDescription()
{
    return format_string(
        questTexts().m_text3.c_str(),
        GetArmyName(m_monsterId, 2));
}

int type_monster_quest::questType()
{
    return 4;
}

bool type_monster_quest::isSatisfied(hero* currentHero)
{
    int owner = currentHero->playerOwner;

    if (owner < 0)
        return false;
    return owner == m_defeatedBy;
}

void type_monster_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER,
                 m_monsterId, -1, 0, -1, 0, -1, 0);
}

void type_monster_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, RES_MONSTER,
                 m_monsterId, -1, 0, -1, 0, -1, 0);
}

void type_monster_quest::notifyMonsterDefeated(TQuestPosition where,
                                                int player)
{
    if (m_defeatedBy >= 0)
        return;
    if (m_position != where)
        return;
    m_defeatedBy = player;
}

void type_monster_quest::load(TAbstractFile* file, int version)
{
    file->read(&m_position, sizeof(m_position));
    m_monsterId = readValue<short>(file);
    m_defeatedBy = readValue<signed char>(file);
    type_quest::load(file, version);
}

void type_monster_quest::loadFromMap(TAbstractFile* file)
{
    int mapMonster;

    file->read(&mapMonster, sizeof(mapMonster));
    m_mapMonster = mapMonster;
    type_quest::loadFromMap(file);
}

void type_experience_quest::loadFromMap(TAbstractFile* file)
{
    int level;

    file->read(&level, sizeof(level));
    m_requiredLevel = level;
    type_quest::loadFromMap(file);
}

void type_monster_quest::save(TAbstractFile* file)
{
    file->write(&m_position, sizeof(m_position));
    writeValue<short>(file, m_monsterId);
    writeValue<unsigned char>(file, static_cast<unsigned char>(m_defeatedBy));

    type_quest::save(file);
}

// Slot 14 does more than the other default-text initializers because a map
// stores this quest's target as an editor object reference. Those two
// strings are the varargs for each of the three localized text columns. The
// packed-point lookup and guarded plural-name lookup are the existing
// game::get_cell and GetArmyName helpers. Every arm of the nine-direction
// if/else ladder is braced; the standalone guards stay unbraced.
void type_monster_quest::setDefaultText()
{
    m_position = gpGame->getMonsterLocationByIdentifier(m_mapMonster);
    if (m_position.x < 0)
        return;

    const TSeerHutQuestText& texts = questTexts();
    m_monsterId = gpGame->get_cell(m_position)->objectIndex;
    const char* monsterName = GetArmyName(m_monsterId, 0);

    std::string direction;
    if (m_position.x < MAP_WIDTH / 3) {
        if (m_position.y < MAP_HEIGHT / 3) {
            direction = cDirections[7];
        } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
            direction = cDirections[5];
        } else {
            direction = cDirections[6];
        }
    } else if (m_position.x > (2 * MAP_WIDTH) / 3) {
        if (m_position.y < MAP_HEIGHT / 3) {
            direction = cDirections[1];
        } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
            direction = cDirections[3];
        } else {
            direction = cDirections[2];
        }
    } else {
        if (m_position.y < MAP_HEIGHT / 3) {
            direction = cDirections[0];
        } else if (m_position.y > (2 * MAP_HEIGHT) / 3) {
            direction = cDirections[4];
        } else {
            direction = cDirections[8];
        }
    }

    if (m_position.z)
        direction += " underground";

    if (m_proposalText.empty())
        m_proposalText = format_string(texts.m_text0.c_str(),
                                     monsterName, direction.c_str());
    if (m_progressText.empty())
        m_progressText = format_string(texts.m_text1.c_str(),
                                     monsterName, direction.c_str());
    if (m_completionText.empty())
        m_completionText = format_string(texts.m_text2.c_str(),
                                       monsterName, direction.c_str());
}

// The vector-owning artifact leaf has its own wrapper/body pair.

int type_artifact_quest::getAIPaymentValue(int player)
{
    int total = 0;

    for (unsigned i = 0; i < m_artifacts.size(); ++i) {
        type_artifact wanted(m_artifacts[i]);

        total += AI_get_value_of_artifact(wanted, player);
    }
    return total;
}

std::string type_artifact_quest::getRequirementText()
{
    std::vector<std::string> requirements;
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        requirements.push_back(akArtifactTraits[m_artifacts[i]].m_name);
    return joinTextList(requirements);
}

std::string type_artifact_quest::getQuestDescription()
{
    return format_string(questTexts().m_text3.c_str(),
                         getRequirementText().c_str());
}

bool type_artifact_quest::isSatisfied(hero* currentHero)
{
    if (m_artifacts.size() == 0)
        return false;
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        if (!currentHero->HasArtifact(m_artifacts[i]))
            return false;
    return true;
}

void type_artifact_quest::takePayment(hero* currentHero)
{
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        currentHero->remove_artifact(m_artifacts[i]);
}

// Slot 4 filters the payload to missing artifacts and keeps both the id and
// name vectors alive across the text choice.
void type_artifact_quest::doProgressDialog(hero* currentHero)
{
    std::vector<TArtifact> missingArtifacts;
    std::vector<std::string> requirements;
    const char* textPointer;
    unsigned i;
    for (i = 0; i < m_artifacts.size(); ++i) {
        if (!currentHero->HasArtifact(m_artifacts[i])) {
            missingArtifacts.push_back(m_artifacts[i]);
            requirements.push_back(akArtifactTraits[m_artifacts[i]].m_name);
        }
    }

    if (m_progressText.length() == 0) {
        const TSeerHutQuestText& texts = questTexts();
        std::string textFormat = texts.m_text1;
        std::string text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
        textPointer = text.c_str();
        showArtifactRequirementsDialog(textPointer, missingArtifacts);
    } else {
        textPointer = m_progressText.c_str();
        showArtifactRequirementsDialog(textPointer, missingArtifacts);
    }
}

// Slot 5 calls that same helper with the full artifact payload. The
// picture kind is assigned inside its loop.
void type_artifact_quest::doProposalDialog()
{
    showArtifactRequirementsDialog(getProposalDialogText().c_str(), m_artifacts);
}

void type_artifact_quest::showArtifactRequirementsDialog(
    const char* text, const std::vector<TArtifact>& artifacts)
{
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    for (unsigned i = 0; i < artifacts.size(); ++i) {
        resource.resource = RES_ARTIFACT;
        resource.qualifier = artifacts[i];
        dialogResources.push_back(resource);
    }
    extended_dialog(text, dialogResources, -1, -1, 0);
}

void type_artifact_quest::load(TAbstractFile* file, int version)
{
    int i = readValue<unsigned char>(file);
    for (; i > 0; --i) {
        short id;

        file->read(&id, sizeof(id));
        TArtifact artifact;
        artifact = TArtifact(id);
        m_artifacts.push_back(artifact);
    }
    type_quest::load(file, version);
}

void type_artifact_quest::loadFromMap(TAbstractFile* file)
{
    int i = readValue<unsigned char>(file);
    for (; i > 0; --i) {
        short id;

        file->read(&id, sizeof(id));
        TArtifact artifact;
        artifact = TArtifact(id);
        m_artifacts.push_back(artifact);
        gpGame->m_artifactDisabled[artifact] = 1;
    }
    type_quest::loadFromMap(file);
}

void type_artifact_quest::save(TAbstractFile* file)
{
    unsigned char count = static_cast<unsigned char>(m_artifacts.size());
    file->write(&count, sizeof(count));
    for (unsigned int i = 0; i < m_artifacts.size(); i++) {
        short id = m_artifacts[i];
        file->write(&id, sizeof(id));
    }

    type_quest::save(file);
}

void type_artifact_quest::setDefaultText()
{
    const TSeerHutQuestText& texts = questTexts();
    std::string requirement;
    requirement = getRequirementText();

    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_text0.c_str(),
                                     requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_text2.c_str(),
                                       requirement.c_str());
}

// The two-vector creature leaf has the second distinct implicit
// wrapper/body pair in the family.

type_creature_quest::type_creature_quest(bool seerHut)
    : type_quest(seerHut)
{
}

int type_creature_quest::getAIPaymentValue(int player)
{
    int total = 0;

    for (unsigned i = 0; i < m_types.size(); ++i)
        total += akCreatureTypeTraits[m_types[i]].AI_value * m_counts[i];
    return total;
}

std::string type_creature_quest::getRequirementText()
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

std::string type_creature_quest::getQuestDescription()
{
    return format_string(questTexts().m_text3.c_str(),
                         getRequirementText().c_str());
}

bool type_creature_quest::isSatisfied(hero* currentHero)
{
    if (m_types.size() == 0)
        return false;
    for (unsigned i = 0; i < m_types.size(); ++i)
        if (currentHero->heroArmy.get_creature_total(m_types[i]) < m_counts[i])
            return false;
    return true;
}

void type_creature_quest::takePayment(hero* currentHero)
{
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

// Slot 4 lists only stacks for which the visitor's whole army is below the
// quest count. The display keeps the full required count (not the deficit),
// both in the localized text fragment and in the packed creature picture.
void type_creature_quest::doProgressDialog(hero* currentHero)
{
    std::string text;
    std::vector<std::string> requirements;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;

    for (unsigned i = 0; i < m_types.size(); ++i) {
        if (currentHero->heroArmy.get_creature_total(m_types[i]) < m_counts[i]) {
            text = format_string(
                "%d %s",
                m_counts[i], GetArmyName(m_types[i], m_counts[i]));
            requirements.push_back(text);

            resource.resource = RES_MONSTER;
            resource.qualifier =
                (static_cast<unsigned long>(
                    static_cast<unsigned short>(m_counts[i])) << 16)
                | static_cast<unsigned short>(m_types[i]);
            dialogResources.push_back(resource);
        }
    }

    if (m_progressText.length() == 0) {
        const TSeerHutQuestText& texts = questTexts();
        std::string textFormat = texts.m_text1;
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = m_progressText;
    }
    extended_dialog(text.c_str(), dialogResources, -1, -1, 0);
}

// Slot 5 shows every requested creature stack. Picture qualifiers use the
// same unsigned 16|16 packing as slot 4. The questText proposal lookup; both
// vectors are destroyed before text without an extra scope.
void type_creature_quest::doProposalDialog()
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
        resource.qualifier =
            (static_cast<unsigned long>(
                static_cast<unsigned short>(m_counts[i])) << 16)
            | static_cast<unsigned short>(m_types[i]);
        dialogResources.push_back(resource);
    }

    if (m_proposalText.length() == 0) {
        std::string textFormat =
            questText(QUEST_TEXT_PROPOSAL);
        if (m_limit >= 0)
            textFormat += getTimeLimitText();
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = getProposalDialogText();
    }
    extended_dialog(text.c_str(), dialogResources, -1, -1, 0);
}

void type_creature_quest::load(TAbstractFile* file, int version)
{
    int i = readValue<unsigned char>(file);
    while (i--) {
        int type;
        int number;

        file->read(&type, sizeof(short));
        TCreatureType creature;
        creature = TCreatureType(type & 0xffff);
        file->read(&number, sizeof(number));
        int amount = number;
        m_counts.push_back(amount);
        m_types.push_back(creature);
    }
    type_quest::load(file, version);
}

void type_creature_quest::loadFromMap(TAbstractFile* file)
{
    int i = readValue<unsigned char>(file);
    while (i--) {
        int type;
        int number;

        file->read(&type, sizeof(short));
        TCreatureType creature;
        creature = TCreatureType(type & 0xffff);
        file->read(&number, sizeof(short));
        int amount = number & 0xffff;
        m_counts.push_back(amount);
        m_types.push_back(creature);
    }
    type_quest::loadFromMap(file);
}

void type_creature_quest::save(TAbstractFile* file)
{
    unsigned char count = static_cast<unsigned char>(m_types.size());
    file->write(&count, sizeof(count));
    for (unsigned int i = 0; i < m_types.size(); i++) {
        writeValue<short>(file, m_types[i]);
        writeValue<int>(file, m_counts[i]);
    }

    type_quest::save(file);
}

void type_creature_quest::setDefaultText()
{
    if (m_completionText.length() == 0) {
        std::string requirement = getRequirementText();
        const TSeerHutQuestText& texts = questTexts();
        std::string text = texts.m_text2;
        m_completionText = format_string(text.c_str(),
                                       requirement.c_str());
    }
}

type_resource_quest::type_resource_quest(bool seerHut)
    : type_quest(seerHut)
{
    memset(m_resources, 0, sizeof(m_resources));
}

int type_resource_quest::getAIPaymentValue(int player)
{
    return AI_resource_cost(player, m_resources);
}

std::string type_resource_quest::getRequirementText()
{
    std::vector<std::string> requirements;
    std::string requirement;
    for (int i = 0; i <= GOLD; i++) {
        if (m_resources[i] > 0) {
            requirement = format_string(
                "%d %s",
                m_resources[i], gResourceNames[i]);
            requirements.push_back(requirement);
        }
    }
    return joinTextList(requirements);
}

std::string type_resource_quest::getQuestDescription()
{
    return format_string(questTexts().m_text3.c_str(),
                         getRequirementText().c_str());
}

// A hero without an owner cannot pay; otherwise every one of the seven
// treasury balances must cover the quest price.
bool type_resource_quest::isSatisfied(hero* currentHero)
{
    int owner = currentHero->playerOwner;
    if (owner < 0)
        return false;

    long* playerResources = gpGame->player[owner].resources;
    int i = 0;
    while (i <= GOLD) {
        if (playerResources[i] < m_resources[i])
            return false;
        ++i;
    }
    return true;
}

void type_resource_quest::takePayment(hero* currentHero)
{
    long* playerResource = gpGame->player[currentHero->playerOwner].resources;
    for (int i = 0; i < NUM_RESOURCES; ++i)
        playerResource[i] -= m_resources[i];
}

void type_resource_quest::doProgressDialog(hero* currentHero)
{
    std::vector<std::string> requirements;
    std::string text;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;
    long* playerResources =
        gpGame->player[currentHero->playerOwner].resources;

    for (int i = 0; i <= GOLD; ++i) {
        if (playerResources[i] < m_resources[i]) {
            text = format_string(
                "%d %s",
                m_resources[i], gResourceNames[i]);
            requirements.push_back(text);

            resource.resource = i;
            resource.qualifier = m_resources[i];
            dialogResources.push_back(resource);
        }
    }

    if (m_progressText.length() == 0) {
        const TSeerHutQuestText& texts = questTexts();
        std::string textFormat = texts.m_text1;
        text = format_string(
            textFormat.c_str(),
            joinTextList(requirements).c_str());
    } else {
        text = m_progressText;
    }
    extended_dialog(text.c_str(), dialogResources, -1, -1, 0);
}

void type_resource_quest::doProposalDialog()
{
    std::vector<type_dialog_resource> dialogResources;
    for (int i = 0; i <= GOLD; ++i) {
        if (m_resources[i] > 0) {
            type_dialog_resource resource;
            resource.resource = i;
            resource.qualifier = m_resources[i];
            dialogResources.push_back(resource);
        }
    }
    extended_dialog(m_proposalText.c_str(), dialogResources, -1, -1, 0);
}

// These three serializers differ between retails.
void type_resource_quest::load(TAbstractFile* file, int version)
{
    file->read(m_resources, sizeof(m_resources));
    type_quest::load(file, version);
}

void type_resource_quest::loadFromMap(TAbstractFile* file)
{
    file->read(m_resources, sizeof(m_resources));
    type_quest::loadFromMap(file);
}

void type_resource_quest::save(TAbstractFile* file)
{
    file->write(m_resources, sizeof(m_resources));

    type_quest::save(file);
}

void type_resource_quest::setDefaultText()
{
    std::vector<std::string> requirements;
    std::string requirement;
    const TSeerHutQuestText& texts = questTexts();
    for (int i = 0; i <= GOLD; i++) {
        if (m_resources[i] > 0) {
            requirement = format_string(
                "%d %s",
                m_resources[i], gResourceNames[i]);
            requirements.push_back(requirement);
        }
    }
    requirement = joinTextList(requirements);
    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_text0.c_str(),
                              requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_text2.c_str(),
                              requirement.c_str());
}

type_be_hero_quest::type_be_hero_quest(bool seerHut)
    : type_quest(seerHut), m_requiredHero(-1)
{
}

bool type_be_hero_quest::isSatisfied(hero* currentHero)
{
    return currentHero->id == m_requiredHero;
}

void type_be_hero_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

void type_be_hero_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

std::string type_be_hero_quest::getRequirementText()
{
    return gpGame->GetHero(m_requiredHero)->name;
}

std::string type_be_hero_quest::getQuestDescription()
{
    return format_string(questTexts().m_text3.c_str(),
                         gpGame->GetHero(m_requiredHero)->name);
}

int type_be_hero_quest::questType()
{
    return 8;
}

void type_be_hero_quest::load(TAbstractFile* file, int version)
{
    short id;

    file->read(&id, sizeof(id));
    m_requiredHero = id;
    type_quest::load(file, version);
}

void type_be_hero_quest::loadFromMap(TAbstractFile* file)
{
    unsigned char id;

    file->read(&id, sizeof(id));
    m_requiredHero = id;
    type_quest::loadFromMap(file);
}

void type_be_hero_quest::save(TAbstractFile* file)
{
    short id = m_requiredHero;
    file->write(&id, sizeof(id));
    type_quest::save(file);
}

void type_be_hero_quest::setDefaultText()
{
    hero* requiredHero = gpGame->GetHero(m_requiredHero);
    const TSeerHutQuestText& texts = questTexts();
    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_text0.c_str(),
                              requiredHero->name);
    if (m_progressText.length() == 0)
        m_progressText = format_string(texts.m_text1.c_str(),
                              requiredHero->name);
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_text2.c_str(),
                              requiredHero->name);
}

type_belong_to_player_quest::type_belong_to_player_quest(bool seerHut)
    : type_quest(seerHut), m_requiredOwner(0)
{
}

bool type_belong_to_player_quest::isSatisfied(hero* currentHero)
{
    return currentHero->playerOwner == m_requiredOwner;
}

void type_belong_to_player_quest::doProgressDialog(hero* currentHero)
{
    NormalDialog(getProgressDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

void type_belong_to_player_quest::doProposalDialog()
{
    NormalDialog(getProposalDialogText().c_str(),
                 NORMAL_DIALOG_DEFAULT, -1, -1, -1,
                 0, -1, 0, -1, 0, -1, 0);
}

std::string type_belong_to_player_quest::getRequirementText()
{
    return std::string();
}

std::string type_belong_to_player_quest::getQuestDescription()
{
    std::string requirement = gColors[m_requiredOwner];
    std::transform(requirement.begin(), requirement.end(),
                   requirement.begin(), ::tolower);
    return format_string(questTexts().m_text3.c_str(),
                         requirement.c_str());
}

int type_belong_to_player_quest::questType()
{
    return 9;
}

void type_belong_to_player_quest::load(TAbstractFile* file, int version)
{
    unsigned char owner;

    file->read(&owner, sizeof(owner));
    m_requiredOwner = owner;
    type_quest::load(file, version);
}

// The slot shares the one-byte reader with type_be_hero_quest.
void type_belong_to_player_quest::loadFromMap(TAbstractFile* file)
{
    unsigned char owner;

    file->read(&owner, sizeof(owner));
    m_requiredOwner = owner;
    type_quest::loadFromMap(file);
}

void type_belong_to_player_quest::save(TAbstractFile* file)
{
    unsigned char owner = static_cast<unsigned char>(m_requiredOwner);
    file->write(&owner, sizeof(owner));

    type_quest::save(file);
}

void type_belong_to_player_quest::setDefaultText()
{
    std::string requirement = gColors[m_requiredOwner];
    std::transform(requirement.begin(), requirement.end(),
                   requirement.begin(), ::tolower);
    const TSeerHutQuestText& texts = questTexts();
    if (m_proposalText.length() == 0)
        m_proposalText = format_string(texts.m_text0.c_str(),
                              requirement.c_str());
    if (m_progressText.length() == 0)
        m_progressText = format_string(texts.m_text1.c_str(),
                              requirement.c_str());
    if (m_completionText.length() == 0)
        m_completionText = format_string(texts.m_text2.c_str(),
                              requirement.c_str());
}

TQuestGuard::TQuestGuard()
{
    m_quest = NULL;
    m_visitedPlayers = 0;
}

void TQuestGuard::doEvent(hero* currentHero, bool humanPlayer,
                          NewmapCell* eventCell, type_point point)
{
    if (!m_quest)
        return;

    if (m_quest->hasExpired()) {
        if (humanPlayer) {
            const TSeerHutTextColumn* row = m_quest->getTextColumn();
            NormalDialog(row->m_name.c_str(),
                         NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        }
        return;
    }

    if (humanPlayer) {
        if (!playerHasInfo(currentHero->playerOwner))
            m_quest->doProposalDialog();
        else if (!m_quest->isSatisfied(currentHero))
            m_quest->doProgressDialog(currentHero);
    }

    m_visitedPlayers |= 1 << giCurPlayer;
    if (!m_quest->isSatisfied(currentHero))
        return;

    if (humanPlayer) {
        NormalDialog(m_quest->getCompletionText().c_str(),
                     NORMAL_DIALOG_YESNO, -1, -1, -1, 0, -1, 0, -1, 0, -1, 0);
        if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT
            && gpWindowManager->dialogReturn != DIALOG_RETURN_CHOICE_1)
            return;
    }

    m_quest->takePayment(currentHero);
    gpAdvManager->EraseAndFizzle(eventCell, point, 1);
    m_quest = NULL;
}

// The quest log's line for this guard, and the ONE reader of the text
// table's fifth column: the quest's own requirement line formatted into
// whatever that column holds. Nullary where the quick-info and rollover
// pair above take a player, which is what TQuestLogWindow's call site
// pushes.
std::string TQuestGuard::getQuestLogText()
{
    return format_string(
        m_quest->questTexts().m_text4.c_str(),
        m_quest->getRequirementText().c_str());
}

std::string TQuestGuard::getQuickInfoText(int player)
{
    std::string text;
    text = gQuickViewText[QUEST_GUARD];

    if (playerHasInfo(player) && m_quest) {
        text += "\n\n";
        text += m_quest->getQuestDescription();
    }

    return text;
}

std::string TQuestGuard::getRolloverText(int player)
{
    std::string text;
    text = gQuickViewText[QUEST_GUARD];

    if (playerHasInfo(player) && m_quest) {
        text += " ";
        text += m_quest->getQuestDescription();
    }

    return text;
}

type_artifact_quest::type_artifact_quest(bool seerHut)
    : type_quest(seerHut)
{
}

// Both legacy seer-hut readers capture the artifact argument before base/member
// construction.
type_artifact_quest::type_artifact_quest(TArtifact artifact, int textRow)
    : type_quest(true)
{
    m_artifacts.push_back(artifact);
    m_textVariant = textRow;
    gpGame->m_artifactDisabled[artifact] = 1;
    setDefaultText();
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

// The savegame reader returns nothing: its one caller, loadQuestGuardList,
// ignores it, as TSeerHut::load's does.
void TQuestGuard::load(TAbstractFile* infile, int saveVersion)
{
    m_quest = createQuest(readValue<unsigned char>(infile), false);
    if (m_quest)
        m_quest->load(infile, saveVersion);
    m_visitedPlayers = readValue<unsigned char>(infile);
}

// The guard's h3m reader and its savegame writer, both reached from
// mapcell/NewfullMap. Each is one byte of quest TYPE through the factory
// and then the quest's own slot 12 or slot 13 - which is a second,
// independent witness for slot 13 being the serializer.
void TQuestGuard::read(TAbstractFile* infile)
{
    m_quest = createQuest(readValue<unsigned char>(infile), false);
    if (m_quest)
        m_quest->loadFromMap(infile);
}

int TQuestGuard::save(TAbstractFile* outfile)
{
    if (!m_quest) {
        writeValue<unsigned char>(outfile, 0);
    } else {
        writeValue<unsigned char>(outfile, m_quest->questType());
        m_quest->save(outfile);
    }

    return writeValue<unsigned char>(outfile, m_visitedPlayers);
}

TSeerHut::TSeerHut()
{
    m_quest = NULL;
    m_visitedPlayers = 0;
    NameIndex = 0;
    CompletedByPlayer = 0;
}

int TSeerHut::getValue(hero* currentHero)
{
    int value = m_reward.getValue(currentHero);

    if (!PlayerHasInfo(currentHero->playerOwner))
        return ::max(value, 20);

    if (m_quest && !m_quest->hasExpired()
        && m_quest->isSatisfied(currentHero))
        return value - m_quest->getAIPaymentValue(currentHero->playerOwner);

    return 0;
}

// The null-quest and expired-deadline branches both record the visit, then
// show DoEmptyDialog to a human; an expired quest must not return before that
// path. The empty arm comes first.
//
// Complete revised the human completion arm: declining returns, while an
// accepted dialog and a sufficiently valuable AI visit converge on the same
// payment/reward tail.
void TSeerHut::DoSeerEvent(hero* current_hero, bool human_player)
{
    if (!m_quest || m_quest->hasExpired()) {
        m_visitedPlayers |= 1 << giCurPlayer;
        if (human_player)
            DoEmptyDialog();
    } else {
        if (human_player) {
            if (!PlayerHasInfo(giCurPlayer))
                m_quest->doProposalDialog();
            else if (!m_quest->isSatisfied(current_hero))
                m_quest->doProgressDialog(current_hero);
        }

        m_visitedPlayers |= 1 << giCurPlayer;
        if (!m_quest->isSatisfied(current_hero))
            return;

        if (human_player) {
            NormalDialog(m_quest->getCompletionText().c_str(),
                         NORMAL_DIALOG_YESNO, -1, -1, m_reward.getRewardType(),
                         m_reward.getRewardExtra(current_hero),
                         -1, 0, -1, 0, -1, 0);

            if (gpWindowManager->dialogReturn != DIALOG_RETURN_ACCEPT
                && gpWindowManager->dialogReturn
                       != DIALOG_RETURN_CHOICE_1)
                return;
        } else if (getValue(current_hero) <= 0)
            return;

        m_quest->takePayment(current_hero);
        m_reward.giveReward(current_hero, human_player);
        m_quest = NULL;
        return;
    }
}

void TSeerHut::DoEmptyDialog()
{
    std::string text;
    int textIndex = rand() % 3;
    text = format_string(
        g_seerHutQuestText[textIndex].m_name.c_str(),
        GetName());
    NormalDialog(text.c_str(), NORMAL_DIALOG_DEFAULT, -1, -1, -1, 0,
                 -1, 0, -1, 0, -1, 0);
}

void TSeerHut::DoCompletionDialog(
    hero* current_hero, bool human_player)
{
    NormalDialog(m_quest->getCompletionText().c_str(),
                 NORMAL_DIALOG_YESNO, -1, -1, GetRewardType(),
                 m_reward.getRewardExtra(current_hero),
                 -1, 0, -1, 0, -1, 0);

    if (gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT
        || gpWindowManager->dialogReturn == DIALOG_RETURN_CHOICE_1) {
        m_quest->takePayment(current_hero);
        m_reward.giveReward(current_hero, human_player);
        m_quest = NULL;
    }
}

int TSeerHut::GetRewardType()
{
    return m_reward.getRewardType();
}

int TSeerReward::getRewardType()
{
    switch (m_rewardType) {
    case eRewardExperience:
        return RES_EXPERIENCE;
    case eRewardMana:
        return RES_MANA;
    case eRewardMorale:
        return RES_GOOD_MORALE;
    case eRewardLuck:
        return RES_GOOD_LUCK;
    case eRewardResource:
        return m_value.m_resource.m_resourceType;
    case eRewardPrimarySkill:
        switch (m_value.m_primarySkill.m_skillType) {
        case ePriSkillAttack:
            return RES_PRIMARY_SKILL_ATTACK;
        case ePriSkillDefense:
            return RES_PRIMARY_SKILL_DEFENSE;
        case ePriSkillPower:
            return RES_PRIMARY_SKILL_POWER;
        case ePriSkillKnowledge:
            return RES_PRIMARY_SKILL_KNOWLEDGE;
        default:
            return -1;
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
        return -1;
    }
}

// Uses the real `AI_get_value_of_artifact(const type_artifact&, long)`.
int TSeerReward::getValue(const hero* currentHero)
{
    switch (m_rewardType) {
    case eRewardExperience:
        return static_cast<int>(m_value.m_experience
            * currentHero->turnExperienceToRVRatio);

    case eRewardMana:
        return currentHero->get_value_of_knowledge() * m_value.m_mana / 20;

    case eRewardMorale:
        return const_cast<hero*>(currentHero)->MoraleIncreaseValue(
            m_value.m_signedLow.m_bonus);

    case eRewardLuck:
        // Retail bug: the luck value is discarded and the arm falls
        // through, so a luck reward is priced as a resource reward.
        const_cast<hero*>(currentHero)->LuckIncreaseValue(
            m_value.m_signedLow.m_bonus);
        // fall through

    case eRewardResource:
    {
        double quantity;
        playerData* player = currentHero->get_player();
        quantity = m_value.m_resource.m_quantity;
        return static_cast<int>(
            quantity * player->ai.resource_value[m_value.m_resource.m_resourceType]);
    }

    case eRewardPrimarySkill:
        switch (m_value.m_primarySkill.m_skillType) {
        case ePriSkillAttack:
        case ePriSkillDefense: {
            int experience = currentHero->GetExperienceIncrement();
            return static_cast<int>(m_value.m_primarySkill.m_bonus
                * currentHero->turnExperienceToRVRatio * experience);
        }
        case ePriSkillPower:
            return m_value.m_primarySkill.m_bonus * currentHero->get_value_of_power();
        case ePriSkillKnowledge:
            return m_value.m_primarySkill.m_bonus * currentHero->get_value_of_knowledge();
        default:
            return 0;
        }

    case eRewardSecondarySkill:
        return const_cast<hero*>(currentHero)->getSeerSkillRewardValue(
            m_value.m_secondarySkill.m_skillType, m_value.m_secondarySkill.m_bonus);

    case eRewardArtifact: {
        if (const_cast<hero*>(currentHero)->get_number_in_backpack(true) >= HERO_BACKPACK_CAPACITY)
            return 0;
        return AI_get_value_of_artifact(
            type_artifact(static_cast<TArtifact>(m_value.m_artifact)),
            currentHero->playerOwner);
    }

    case eRewardSpell:
        return currentHero->valueOfSpell(SpellID(m_value.m_spell));

    case eRewardCreature:
        return akCreatureTypeTraits[m_value.m_creature.m_creatureType].AI_value
            * m_value.m_creature.m_count;

    default:
        return 0;
    }
}

void TSeerReward::giveReward(hero* currentHero, bool humanPlayer)
{
    switch (m_rewardType) {
    case eRewardExperience:
        currentHero->GiveExperience(static_cast<int>(
            currentHero->GetExperienceBonusFactor() * m_value.m_experience),
            1, true);
        break;

    case eRewardMana:
    {
        int amount;
        if (currentHero->mana + m_value.m_mana > 999)
            amount = 999 - currentHero->mana;
        else if (currentHero->mana + m_value.m_mana < 0)
            amount = currentHero->mana;
        else
            amount = m_value.m_mana;
        currentHero->mana += amount;
        break;
    }

    case eRewardMorale:
        currentHero->moraleBonus += m_value.m_signedLow.m_bonus;
        break;

    case eRewardLuck:
        currentHero->luckBonus += m_value.m_signedLow.m_bonus;
        break;

    case eRewardResource:
        currentHero->GiveResource(m_value.m_resource.m_resourceType,
                                  m_value.m_resource.m_quantity);
        break;

    case eRewardPrimarySkill:
        currentHero->AdjustPrimarySkill(m_value.m_primarySkill.m_skillType,
                                        m_value.m_primarySkill.m_bonus);
        break;

    case eRewardSecondarySkill:
    {
        int skill = m_value.m_secondarySkill.m_skillType;
        int bonus = m_value.m_secondarySkill.m_bonus;
        if (currentHero->get_secondary_skill(TSecondarySkill(skill)) == eMasteryNone) {
            if (currentHero->numSSs < kNumSecSkillsPerHero) {
                currentHero->GiveSS(skill, bonus);
                break;
            }
        }
        if (currentHero->get_secondary_skill(TSecondarySkill(skill)) > 0
            && currentHero->get_secondary_skill(TSecondarySkill(skill)) < bonus)
            currentHero->GiveSS(skill,
                bonus - currentHero->get_secondary_skill(TSecondarySkill(skill)));
        break;
    }

    case eRewardArtifact:
        if (currentHero->get_number_in_backpack(true) < HERO_BACKPACK_CAPACITY) {
            type_artifact artifact;
            artifact.type = TArtifact(m_value.m_artifact);
            currentHero->GiveArtifact(artifact, 1, true);
            if (!humanPlayer)
                AI_equip_artifacts(currentHero);
        }
        break;

    case eRewardSpell:
        if (currentHero->IsWieldingArtifact(eArtifactSpellbook)
            && akSpellTraits[m_value.m_spell].m_level
                <= currentHero->get_secondary_skill(eSecSkillWisdom) + 2
            && !currentHero->is_in_spellbook(SpellID(m_value.m_spell)))
            currentHero->AddSpell(m_value.m_spell);
        break;

    case eRewardCreature:
        if (!currentHero->heroArmy.Add(m_value.m_creature.m_creatureType,
                                   m_value.m_creature.m_count, -1)) {
            if (humanPlayer) {
                TCreatureType creature;
                creature = TCreatureType(m_value.m_creature.m_creatureType);
                do_monster_join_dialog(currentHero, creature,
                    m_value.m_creature.m_count);
            } else {
                TCreatureType creature;
                creature = TCreatureType(m_value.m_creature.m_creatureType);
                AI_join_decision(currentHero, creature,
                    m_value.m_creature.m_count);
            }
        }
        break;
    }
}

int TSeerReward::getRewardExtra(const hero* thisHero)
{
    switch (m_rewardType) {
    case eRewardExperience:
        return static_cast<int>(
            const_cast<hero*>(thisHero)->GetExperienceBonusFactor()
            * m_value.m_experience);
    case eRewardMana:
        return m_value.m_mana;
    case eRewardMorale:
    case eRewardLuck:
        return m_value.m_signedLow.m_bonus;
    case eRewardResource:
        return m_value.m_resource.m_quantity;
    case eRewardPrimarySkill:
        return m_value.m_primarySkill.m_bonus;
    case eRewardSecondarySkill:
        return m_value.m_secondarySkill.m_skillType * 3
            + m_value.m_secondarySkill.m_bonus + 2;
    case eRewardArtifact:
        return m_value.m_artifact;
    case eRewardSpell:
        return m_value.m_spell;
    case eRewardCreature:
        return static_cast<unsigned short>(m_value.m_creature.m_creatureType)
            | (static_cast<unsigned short>(m_value.m_creature.m_count) << 16);
    default:
        return -1;
    }
}

int TSeerHut::save(TAbstractFile* outfile)
{
    if (!m_quest) {
        writeValue<unsigned char>(outfile, 0);
    } else {
        writeValue<unsigned char>(outfile, m_quest->questType());
        m_quest->save(outfile);
    }

    outfile->write(&m_reward, sizeof(m_reward));

    writeValue<unsigned char>(outfile, CompletedByPlayer);
    writeValue<unsigned char>(outfile, m_visitedPlayers);
    return writeValue<unsigned char>(outfile, NameIndex);
}

// getName stays the boundary in all three text callers.
std::string TSeerHut::getSeerLogText()
{
    std::string logFormat =
        m_quest->questTexts().m_text4;
    return format_string(
        logFormat.c_str(),
        m_quest->getRequirementText().c_str(),
        GetName());
}

// The TQuestGuard pair's TSeerHut twin: this one takes " " and is
// SetRolloverText's; the next takes "\n\n" and is QuickInfo's.
std::string TSeerHut::getRolloverText(int player) const
{
    if (!PlayerHasInfo(static_cast<unsigned char>(player)))
        return gQuickViewText[SEER];

    std::string text;
    text = format_string(
        GameText->GetText(GENERAL_TEXT_SEER_HUT_NAME_FORMAT),
        GetName());

    if (m_quest) {
        text += " ";
        text += m_quest->getQuestDescription();
    }

    return text;
}

std::string TSeerHut::getQuickInfoText(int player) const
{
    if (!PlayerHasInfo(static_cast<unsigned char>(player)))
        return gQuickViewText[SEER];

    std::string text;
    text = format_string(
        GameText->GetText(GENERAL_TEXT_SEER_HUT_NAME_FORMAT),
        GetName());

    if (m_quest) {
        text += "\n\n";
        text += m_quest->getQuestDescription();
    }

    return text;
}

// The SeerHutList twin of TQuestGuard::read, reached from readObject's SEER
// arm on the temporary hut it has just default-constructed. Three parts.
//
// The quest. Restoration of Erathia's map format has no quest record at all:
// the seer hut carries one artifact ordinal, and the reader synthesises the
// quest around it - a type_artifact_quest whose single artifact is that
// ordinal, whose m_textVariant row is picked at random out of three, and
// whose artifact is struck off the map's own pool. Every later format reads
// the quest type byte and hands the record to the factory, exactly as the
// guard's reader does; the only difference from TQuestGuard::read is the
// seerHut argument, which is 1 here and 0 there.
//
// The reward uses typed scalar readers: unsigned bytes for the reward kind
// and positive bonuses, signed bytes for skill/resource selectors, signed
// artifact/creature shorts, and an unsigned creature count. These preserve
// the conversions without reading partial values into uninitialized
// integers. The two trailing reserved bytes are still consumed.
//
// The name. Every hut takes an unused entry from gpSeerHutNames: a byte per
// name, all set, then cleared for each name the map's existing huts already
// hold, then a random one of what is left. The count subtracted from the
// name total is the hut list's own size, recomputed from a fresh gpGame
// (loaded twice).
static type_quest* readQuestFromMap(TAbstractFile* infile,
                                    bool seerHut)
{
    unsigned char questType = readValue<unsigned char>(infile);
    type_quest* quest = createQuest(questType, seerHut);
    if (quest)
        quest->loadFromMap(infile);
    return quest;
}

void TSeerHut::read(TAbstractFile* infile)
{
    if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
        int textRow = rand() % 3;
        // The signed serialized ordinal is promoted before the sentinel guard
        // and kept for the artifact constructor.
        int artifact = readValue<signed char>(infile);
        if (artifact == -1) {
            m_quest = NULL;
        } else {
            m_quest = new type_artifact_quest(
                static_cast<TArtifact>(artifact), textRow);
        }
    } else {
        m_quest = readQuestFromMap(infile, true);
    }

    CompletedByPlayer = 0;
    m_reward.m_rewardType = readValue<unsigned char>(infile);

    switch (m_reward.m_rewardType) {
    case eRewardExperience: {
        m_reward.m_value.m_experience = readLittleEndianValue<int>(infile);
        break;
    }

    case eRewardMana: {
        m_reward.m_value.m_mana = readLittleEndianValue<int>(infile);
        break;
    }

    case eRewardMorale: {
        m_reward.m_value.m_signedLow.m_bonus =
            readValue<unsigned char>(infile);
        break;
    }

    case eRewardLuck: {
        m_reward.m_value.m_signedLow.m_bonus =
            readValue<unsigned char>(infile);
        break;
    }

    case eRewardResource: {
        m_reward.m_value.m_resource.m_resourceType =
            readValue<signed char>(infile);
        m_reward.m_value.m_resource.m_quantity =
            readLittleEndianValue<int>(infile);
        break;
    }

    case eRewardPrimarySkill: {
        m_reward.m_value.m_primarySkill.m_skillType =
            readValue<signed char>(infile);
        m_reward.m_value.m_primarySkill.m_bonus =
            readValue<unsigned char>(infile);
        break;
    }

    case eRewardSecondarySkill: {
        m_reward.m_value.m_secondarySkill.m_skillType =
            readValue<signed char>(infile);
        m_reward.m_value.m_secondarySkill.m_bonus =
            readValue<signed char>(infile);
        break;
    }

    case eRewardArtifact:
        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_reward.m_value.m_artifact = readValue<unsigned char>(infile);
        } else {
            m_reward.m_value.m_artifact = readLittleEndianValue<short>(infile);
        }
        break;

    case eRewardSpell: {
        m_reward.m_value.m_spell = readValue<unsigned char>(infile);
        break;
    }

    case eRewardCreature: {
        if (gpGame->sMapHeader.iVersion == MAP_FORMAT_RESTORATION_OF_ERATHIA) {
            m_reward.m_value.m_creature.m_creatureType =
                readValue<unsigned char>(infile);
        } else {
            m_reward.m_value.m_creature.m_creatureType =
                readLittleEndianValue<short>(infile);
        }
        m_reward.m_value.m_creature.m_count =
            readLittleEndianValue<unsigned short>(infile);
        break;
    }
    }

    readValue<short>(infile);  // reserved bytes

    std::vector<bool> nameAvailable(g_seerHutNameList.size());
    unsigned int name;
    for (name = 0; name < nameAvailable.size(); ++name)
        nameAvailable[name] = true;

    unsigned int hut;
    for (hut = 0; hut < gpGame->worldMap.SeerHutList.size(); ++hut)
        nameAvailable[gpGame->worldMap.SeerHutList[hut].NameIndex] = false;

    int pick = rand()
        % (nameAvailable.size() - gpGame->worldMap.SeerHutList.size());
    unsigned int chosen;
    for (chosen = 0; chosen < nameAvailable.size(); ++chosen) {
        if (nameAvailable[chosen]) {
            if (--pick < 0)
                break;
        }
    }
    NameIndex = chosen;
}

// Complete reuses one byte scratch for every scalar read, through the
// shared value reader.
void TSeerHut::load(TAbstractFile* infile, int saveVersion)
{
    if (saveVersion < 28) {
        int intBuffer;
        infile->read(&intBuffer, sizeof(intBuffer));
        infile->read(&m_reward, sizeof(m_reward));
        bool noQuest = readValue<unsigned char>(infile) != 0;
        CompletedByPlayer = readValue<unsigned char>(infile);
        m_visitedPlayers = readValue<unsigned char>(infile);
        readValue<unsigned char>(infile);  // reserved legacy byte
        int textRow = readValue<unsigned char>(infile);
        NameIndex = readValue<unsigned char>(infile);
        if (noQuest || intBuffer == -1)
            m_quest = NULL;
        else
            m_quest = new type_artifact_quest(
                static_cast<TArtifact>(intBuffer), textRow);
    } else {
        type_quest* newQuest = createQuest(readValue<unsigned char>(infile), true);
        m_quest = newQuest;
        if (newQuest)
            newQuest->load(infile, saveVersion);
        infile->read(&m_reward, sizeof(m_reward));
        CompletedByPlayer = readValue<unsigned char>(infile);
        m_visitedPlayers = readValue<unsigned char>(infile);
        NameIndex = readValue<unsigned char>(infile);
    }
}

// The shared single-string insertion and its library helpers;
// CreatureBankEvent and five quest dialogs (artifact/creature/resource
// proposals, creature progress and resource text) call it.
