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
//
// Evidence: the Dreamcast hut handled a single artifact and kept
// its own dialogs. Complete uses nine derived quests. NewfullMap
// registers the loaded quests and owns both lists of locations.

// Use the localized conjunction before the last item.
VA(0x0056c960, 0x216)
MAC_ADDRESS(0x163f0c, 0xe8)
OD_ADDRESS(0x65ce30, 0xe1)
std::string joinTextList(const std::vector<std::string>& items)
{
    int i;
    std::string result;

    for (i = 0; i < items.size(); ++i) {
        if (i > 0) {
            if (i == items.size() - 1)
                result += (*GameText)[GENERAL_TEXT_LIST_AND];
            else
                result += DATA_COMPGEN(0x0066032c, seerHutListSeparator, ", ");
        }
        result += items[i];
    }

    return result;
}

VA_COMPGEN(0x0056cbe0, 0x21, SCALAR_DELETING_DTOR, type_quest)

VA(0x0056cb80, 0x5F)
MAC_ADDRESS(0x163ff4, 0x98)
OD_ADDRESS(0x65cf50, 0xa5)
type_quest::type_quest(bool seerHut)
{
    m_seerHut = seerHut;
    m_textVariant = rand() % kNumQuestTextVariants;
    m_limit = QUEST_NO_DEADLINE;
}

VA(0x0056cc10, 0xA0)
MAC_ADDRESS(0x16408c, 0x78)
OD_ADDRESS(0x65d070, 0x6e)
type_quest::~type_quest()
{
}

// Most quests have no price and ignore one or both defeat reports.
//
// Evidence: SoD and Mac keep these four default methods out of line.
// Windows folds AI_cost with the body at 0x4ec560, complete_quest with
// 0x485d80 and both defeat methods with 0x5bc7e0. Defining the methods
// in the class changes which bodies can fold together.
MAC_ADDRESS(0x164104, 0x8)
int type_quest::AI_cost(int player) const
{
    return 0;
}

// Retail bug: the map editor counts the deadline's days from 0, and turns
// count from 1. A quest ends one day before the day its maker chose, and
// a deadline on the first day is over before anybody can meet it.
VA(0x0056ccb0, 0x44)
MAC_ADDRESS(0x16410c, 0x60)
OD_ADDRESS(0x65d120, 0x39)
bool type_quest::deadline_expired() const
{
    if (m_limit < 0)
        return false;
    return m_limit < gpGame->get_current_turn();
}

MAC_ADDRESS(0x16416c, 0x4)
void type_quest::complete_quest(hero* currentHero)
{
}

MAC_ADDRESS(0x164170, 0x4)
void type_quest::hero_defeated(THeroID heroId, int player)
{
}

MAC_ADDRESS(0x164174, 0x4)
void type_quest::monster_defeated(type_point where, int player)
{
}

// A save records the kind of location and text variant. A map
// definition gets both from the constructor. The deadline and the
// three messages follow in the same order in either format.
//
// Evidence: in both readers each returned string dies before the
// next call. The inline read_string32 definition in map_io.h keeps
// the first cleanup out of line and expands the other two. Keeping
// references to all three results changes their lifetimes.
VA(0x0056cd00, 0x14F)
MAC_ADDRESS(0x164178, 0x134)
OD_ADDRESS(0x65d1d0, 0x137)
void type_quest::read(TAbstractFile* file, int version)
{
    m_seerHut = read_uchar(file);
    m_textVariant = read_uchar(file);
    m_limit = read_long(file);
    m_proposalText = read_string32(file);
    m_progressText = read_string32(file);
    m_completionText = read_string32(file);
}

VA(0x0056ce50, 0x11E)
MAC_ADDRESS(0x1642ac, 0xe0)
OD_ADDRESS(0x65d360, 0x103)
void type_quest::read_definition(TAbstractFile* file)
{
    m_limit = read_long(file);
    m_proposalText = read_string32(file);
    m_progressText = read_string32(file);
    m_completionText = read_string32(file);
}

// Evidence: all nine Mac writers call this after the requirement.
// The by-value write_long reuses the file argument slot at 0x56cfa6.
// A separate deadline local changes the frame and the derived writers.
VA(0x0056cf70, 0xCD)
MAC_ADDRESS(0x16438c, 0x180)  // MAC_ABSTRACTION_FROM(tokens1:f18948c66898,25.7812): the staged deadline local is the canonical by-value little-endian writer (Windows 99.22% -> 100%); CodeWarrior homes the expanded helper's parameter in another slot (20.39% -> 17.79% measured on this tree).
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
VA(0x0056d040, 0x1F7)
MAC_ADDRESS(0x16450c, 0x108)
std::string type_quest::get_deadline_text() const
{
    int days = gpGame->get_current_turn();
    std::string text(DATA_COMPGEN(0x00660330, questTimeLimitSeparator, " "));
    days = m_limit - days;
    text += format_string(get_text().m_timeLimitFormat.c_str(), days);
    return text;
}

VA(0x0056d240, 0xCA)
MAC_ADDRESS(0x164614, 0x78)
OD_ADDRESS(0x65d680, 0xac)
std::string type_quest::get_progress_text() const
{
    if (m_limit < 0)
        return m_progressText;
    return m_progressText + get_deadline_text();
}

VA(0x0056d310, 0xCA)
MAC_ADDRESS(0x1646f4, 0x78)
OD_ADDRESS(0x65d760, 0xac)
std::string type_quest::get_proposal_text() const
{
    if (m_limit < 0)
        return m_proposalText;
    return m_proposalText + get_deadline_text();
}

MAC_ADDRESS(0x16476c, 0x40)
type_experience_quest::type_experience_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_requiredLevel = 0;
}

VA(0x0056d3e0, 0x2A)
MAC_ADDRESS(0x1647ac, 0x34)
OD_ADDRESS(0x65d910, 0x3f)
std::string type_experience_quest::get_goal_text() const
{
    return format_string(DATA_COMPGEN(0x00660a1c, decimalFormat, "%d"),
                         m_requiredLevel);
}

VA(0x0056d410, 0x72)
MAC_ADDRESS(0x1647e0, 0x9c)
OD_ADDRESS(0x65d960, 0x4d)
std::string type_experience_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         m_requiredLevel);
}

// Evidence: SoD and Mac place all nine get_type methods after their
// descriptions. Windows folds five constants with event_record.cpp.
// In-class definitions prevent those folds.
MAC_ADDRESS(0x16487c, 0x8)
type_quest_type type_experience_quest::get_type() const
{
    return eQuestAchieveExperienceLevel;
}

VA(0x0056d490, 0x1A)
MAC_ADDRESS(0x164884, 0x1c)
OD_ADDRESS(0x65d9e0, 0x27)
bool type_experience_quest::can_complete_quest(const hero* currentHero)
{
    return currentHero->Level >= m_requiredLevel;
}

VA(0x0056d4b0, 0x9F)
MAC_ADDRESS(0x1648a0, 0x80)
OD_ADDRESS(0x65da10, 0x8b)
void type_experience_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, DIALOG_CENTER, RES_EXPERIENCE, m_requiredLevel);
}

VA(0x0056d550, 0x9B)
MAC_ADDRESS(0x164920, 0x80)
OD_ADDRESS(0x65dac0, 0x89)
void type_experience_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, DIALOG_CENTER, RES_EXPERIENCE, m_requiredLevel);
}

VA(0x0056d5f0, 0x35)
MAC_ADDRESS(0x1649a0, 0x7c)
OD_ADDRESS(0x65db70, 0x3c)
void type_experience_quest::read(TAbstractFile* file, int version)
{
    m_requiredLevel = read_ushort(file);
    type_quest::read(file, version);
}

// SoD 3.1 (0x65dbc0) and Mac both place this between load and save.
// Complete keeps the identical reader in the monster quest.
VA(0x0056edf0, 0x2B)
MAC_ADDRESS(0x164a1c, 0x68)
void type_experience_quest::read_definition(TAbstractFile* file)
{
    m_requiredLevel = read_ulong(file);
    type_quest::read_definition(file);
}

VA(0x0056d630, 0xE1)
MAC_ADDRESS(0x164a84, 0x68)
void type_experience_quest::save(TAbstractFile* file)
{
    write_ushort(file, m_requiredLevel);
    type_quest::save(file);
}

VA(0x0056d720, 0x23E)
MAC_ADDRESS(0x164aec, 0x14c)
OD_ADDRESS(0x65dc50, 0x151)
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

MAC_ADDRESS(0x164c38, 0x4c)
type_skill_quest::type_skill_quest(bool seerHut)
    : type_quest(seerHut)
{
    memset(m_requiredSkills, 0, sizeof(m_requiredSkills));
}

VA(0x0056d960, 0x22)
MAC_ADDRESS(0x164c84, 0x30)
OD_ADDRESS(0x65ded0, 0x3b)
std::string type_skill_quest::get_goal_text() const
{
    return get_skill_string(m_requiredSkills);
}

MAC_COMPGEN_ADDRESS(0x16b58c, 0x60, IMPLICIT_DTOR, type_skill_quest)

VA(0x0056d990, 0xD3)
MAC_ADDRESS(0x164cb4, 0xb8)
OD_ADDRESS(0x65df20, 0x9e)
std::string type_skill_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         get_skill_string(m_requiredSkills).c_str());
}

MAC_ADDRESS(0x164d6c, 0x8)
type_quest_type type_skill_quest::get_type() const
{
    return eQuestAchievePrimarySkillLevel;
}

VA(0x0056da70, 0x60)
MAC_ADDRESS(0x164d74, 0xd0)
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
//
// Evidence: Mac 0x164e44 keeps one helper for the three calls.
// Keeping the descriptor outside the loop matches the Windows
// frame in do_progress_dialog.
MAC_ADDRESS(0x164e44, 0xc0)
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
//
// Evidence: Mac 0x164f28..0x164ff4 stores either the requirement
// or zero. A named current level adds a stack slot. The Windows
// inlining depends on get_skill_string remaining a candidate.
VA(0x0056dad0, 0x28C)
MAC_ADDRESS(0x164f04, 0x250)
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

VA(0x0056dd60, 0xF5)
MAC_ADDRESS(0x165154, 0x54)
void type_skill_quest::do_proposal_dialog()
{
    do_dialog(get_proposal_text().c_str(), m_requiredSkills);
}

VA(0x0056de60, 0x29)
MAC_ADDRESS(0x1651a8, 0x6c)
OD_ADDRESS(0x65e3f0, 0x39)
void type_skill_quest::read(TAbstractFile* file, int version)
{
    file->read(m_requiredSkills, sizeof(m_requiredSkills));
    type_quest::read(file, version);
}

VA(0x0056de90, 0x25)
MAC_ADDRESS(0x165214, 0x5c)
OD_ADDRESS(0x65e440, 0x35)
void type_skill_quest::read_definition(TAbstractFile* file)
{
    file->read(m_requiredSkills, sizeof(m_requiredSkills));
    type_quest::read_definition(file);
}

VA(0x0056dec0, 0xD7)
MAC_ADDRESS(0x165270, 0x5c)
OD_ADDRESS(0x65e490, 0x35)
void type_skill_quest::save(TAbstractFile* file)
{
    file->write(m_requiredSkills, sizeof(m_requiredSkills));

    type_quest::save(file);
}

// A positive element selects the skill. Its displayed value comes
// from the original requirement.
//
// Evidence: adding braces to the one-statement if raises the VC6 cost
// from 174 to 176. This prevents saving the body for inlining and
// changes both update and do_progress_dialog. The precise brace style
// is inferred.
VA(0x0056dfa0, 0x124)
MAC_ADDRESS(0x1652cc, 0xc4)
OD_ADDRESS(0x65e4e0, 0xe9)
std::string type_skill_quest::get_skill_string(
    const char skills[kNumPrimarySkills]) const
{
    int i;
    std::vector<std::string> requirements;
    for (i = 0; i < kNumPrimarySkills; ++i) {
        if (skills[i] > 0)
            requirements.push_back(format_string(
                DATA_COMPGEN(0x00683220, skillRequirementFormat, "%s %i"),
                gStatNames[i], m_requiredSkills[i]));
    }
    return joinTextList(requirements);
}

// Progress is filled in at the visit, when the hero's skills are known.
VA(0x0056e0d0, 0x169)
MAC_ADDRESS(0x165390, 0x144)
OD_ADDRESS(0x65e610, 0x116)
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

MAC_ADDRESS(0x1654d4, 0x4c)
type_defeat_hero_quest::type_defeat_hero_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_mapIdentifier = 0;
    m_targetHero = eHeroNone;
    m_satisfiedMask = 0;
}

VA(0x0056e240, 0xF2)
MAC_ADDRESS(0x165520, 0x54)
OD_ADDRESS(0x65e850, 0x49)
std::string type_defeat_hero_quest::get_goal_text() const
{
    return gpGame->GetHero(m_targetHero)->name;
}

MAC_COMPGEN_ADDRESS(0x16b52c, 0x60, IMPLICIT_DTOR, type_defeat_hero_quest)

VA(0x0056e340, 0x8B)
MAC_ADDRESS(0x165574, 0xc8)
OD_ADDRESS(0x65e8b0, 0x5c)
std::string type_defeat_hero_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         gpGame->GetHero(m_targetHero)->name);
}

VA(0x0056e3d0, 0x06)
MAC_ADDRESS(0x16563c, 0x8)
type_quest_type type_defeat_hero_quest::get_type() const
{
    return eQuestDefeatHero;
}

VA(0x0056e3e0, 0x29)
MAC_ADDRESS(0x165644, 0x38)
OD_ADDRESS(0x65e950, 0x42)
bool type_defeat_hero_quest::can_complete_quest(const hero* currentHero)
{
    if (currentHero->playerOwner < 0)
        return false;
    return (m_satisfiedMask & (1 << currentHero->playerOwner)) != 0;
}

VA(0x0056e410, 0x99)
MAC_ADDRESS(0x16567c, 0x74)
void type_defeat_hero_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

VA(0x0056e4b0, 0x95)
MAC_ADDRESS(0x1656f0, 0x74)
void type_defeat_hero_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

VA(0x0056e550, 0x26)
MAC_ADDRESS(0x165764, 0x30)
void type_defeat_hero_quest::hero_defeated(THeroID heroId, int player)
{
    if (player < 0 || heroId != m_targetHero)
        return;
    m_satisfiedMask |= 1 << player;
}

VA(0x0056e580, 0x6E)
MAC_ADDRESS(0x165794, 0xc0)
OD_ADDRESS(0x65eb60, 0x6f)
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
MAC_ADDRESS(0x165854, 0x68)
void type_defeat_hero_quest::read_definition(TAbstractFile* file)
{
    m_mapIdentifier = read_ulong(file);
    type_quest::read_definition(file);
}

VA(0x0056e5f0, 0xF4)
MAC_ADDRESS(0x1658bc, 0x8c)
OD_ADDRESS(0x65ec30, 0x48)
void type_defeat_hero_quest::save(TAbstractFile* file)
{
    write_short(file, m_targetHero);
    write_uchar(file, static_cast<unsigned char>(m_satisfiedMask));

    type_quest::save(file);
}

VA(0x0056e6f0, 0x29E)
MAC_ADDRESS(0x165948, 0x1e4)
OD_ADDRESS(0x65ec90, 0x1bc)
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

MAC_ADDRESS(0x165b2c, 0x50)
type_monster_quest::type_monster_quest(bool seerHut)
    : type_quest(seerHut)
{
    m_defeatedBy = -1;
    m_position.x = -1;
    m_creatureType = eCreatureNone;
}

// Quest descriptions use the plural name even for a single creature.
VA(0x0056ea30, 0xF9)
MAC_ADDRESS(0x165b7c, 0x54)
OD_ADDRESS(0x65eff0, 0x45)
std::string type_monster_quest::get_goal_text() const
{
    return GetArmyName(m_creatureType);
}

MAC_COMPGEN_ADDRESS(0x16b4cc, 0x60, IMPLICIT_DTOR, type_monster_quest)

VA(0x0056eb30, 0x90)
MAC_ADDRESS(0x165bd0, 0xc8)
OD_ADDRESS(0x65f050, 0x58)
std::string type_monster_quest::get_rollover_text() const
{
    return format_string(
        get_quest_text().m_descriptionFormat.c_str(),
        GetArmyName(m_creatureType));
}

VA(0x0056ebc0, 0x06)
MAC_ADDRESS(0x165c98, 0x8)
type_quest_type type_monster_quest::get_type() const
{
    return eQuestDefeatMonster;
}

VA(0x0056ebd0, 0x26)
MAC_ADDRESS(0x165ca0, 0x28)
OD_ADDRESS(0x65f0e0, 0x39)
bool type_monster_quest::can_complete_quest(const hero* currentHero)
{
    int owner = currentHero->playerOwner;

    if (owner < 0)
        return false;
    return owner == m_defeatedBy;
}

VA(0x0056ec00, 0x9F)
MAC_ADDRESS(0x165cc8, 0x80)
OD_ADDRESS(0x65f130, 0x8b)
void type_monster_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, DIALOG_CENTER, RES_MONSTER, m_creatureType);
}

VA(0x0056eca0, 0x9B)
MAC_ADDRESS(0x165d48, 0x80)
OD_ADDRESS(0x65f1e0, 0x89)
void type_monster_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT,
                 DIALOG_CENTER, DIALOG_CENTER, RES_MONSTER, m_creatureType);
}

VA(0x0056ed40, 0x45)
MAC_ADDRESS(0x165dc8, 0xb0)
void type_monster_quest::monster_defeated(type_point where, int player)
{
    if (m_defeatedBy >= 0)
        return;
    if (where != m_position)
        return;
    m_defeatedBy = player;
}

VA(0x0056ed90, 0x51)
MAC_ADDRESS(0x165e78, 0xc0)
OD_ADDRESS(0x65f2f0, 0x63)
void type_monster_quest::read(TAbstractFile* file, int version)
{
    file->read(&m_position, sizeof(m_position));
    m_creatureType = read_short(file);
    m_defeatedBy = read_char(file);
    type_quest::read(file, version);
}

MAC_ADDRESS(0x165f38, 0x68)
void type_monster_quest::read_definition(TAbstractFile* file)
{
    m_mapIdentifier = read_ulong(file);
    type_quest::read_definition(file);
}

VA(0x0056ee20, 0xFE)
MAC_ADDRESS(0x165fa0, 0xac)
OD_ADDRESS(0x65f3b0, 0x5c)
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
VA(0x0056ef20, 0x57C)
MAC_ADDRESS(0x16604c, 0x490)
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
            direction += DATA_COMPGEN(0x00683228, questUndergroundSuffix,
                                      " underground");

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

VA_COMPGEN(0x0056e990, 0xA0, IMPLICIT_DTOR, type_experience_quest)
MAC_COMPGEN_ADDRESS(0x16b5ec, 0x60, IMPLICIT_DTOR, type_experience_quest)

// Evidence: SoD 0x65f8e0 follows the monster quest. VC6 emits the
// vtable here, behind the monster quest's table, even when the
// constructor itself expands into the factory.
MAC_ADDRESS(0x1664dc, 0x5c)
type_artifact_quest::type_artifact_quest(bool seerHut)
    : type_quest(seerHut)
{
}

VA_COMPGEN(0x0056f4a0, 0x21, SCALAR_DELETING_DTOR, type_artifact_quest)

VA_COMPGEN(0x0056f4d0, 0xC2, IMPLICIT_DTOR, type_artifact_quest)
MAC_COMPGEN_ADDRESS(0x16b450, 0x7c, IMPLICIT_DTOR, type_artifact_quest)

VA(0x0056f5a0, 0x4C)
MAC_ADDRESS(0x166540, 0x78)
OD_ADDRESS(0x65fa30, 0x75)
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
//
// Evidence: Mac 0x1665b8 takes the artifact and text variant and
// passes true to the base. Both Windows readers initialize the
// quest and its text inside the allocation-success branch.
MAC_ADDRESS(0x1665b8, 0xb8)
type_artifact_quest::type_artifact_quest(TArtifact artifact, int textVariant)
    : type_quest(true)
{
    m_artifacts.push_back(artifact);
    m_textVariant = textVariant;
    gpGame->reservedArtifactInfo[artifact] = true;
    update();
}

VA(0x0056f5f0, 0x136)
MAC_ADDRESS(0x166670, 0xb4)
OD_ADDRESS(0x65fba0, 0xe0)
std::string type_artifact_quest::get_goal_text() const
{
    std::vector<std::string> requirements;
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        requirements.push_back(akArtifactTraits[m_artifacts[i]].m_name);
    return joinTextList(requirements);
}

VA(0x0056f730, 0xCF)
MAC_ADDRESS(0x166724, 0xc0)
std::string type_artifact_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         get_goal_text().c_str());
}

MAC_ADDRESS(0x1667e4, 0x8)
type_quest_type type_artifact_quest::get_type() const
{
    return eQuestBringArtifacts;
}

VA(0x0056f800, 0x58)
MAC_ADDRESS(0x1667ec, 0x9c)
OD_ADDRESS(0x65fda0, 0x75)
bool type_artifact_quest::can_complete_quest(const hero* currentHero)
{
    if (m_artifacts.size() == 0)
        return false;
    for (unsigned i = 0; i < m_artifacts.size(); ++i)
        if (!currentHero->HasArtifact(m_artifacts[i]))
            return false;
    return true;
}

VA(0x0056f860, 0x37)
MAC_ADDRESS(0x166888, 0x74)
OD_ADDRESS(0x65fe40, 0x53)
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
VA(0x0056f8a0, 0x313)
MAC_ADDRESS(0x1668fc, 0x1e8)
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

VA(0x0056fbc0, 0xE6)
MAC_ADDRESS(0x166ae4, 0x54)
void type_artifact_quest::do_proposal_dialog()
{
    do_dialog(get_proposal_text().c_str(), m_artifacts);
}

MAC_ADDRESS(0x166b38, 0xa4)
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

VA(0x0056fcb0, 0x1EE)
MAC_ADDRESS(0x166bdc, 0xac)
OD_ADDRESS(0x660290, 0x76)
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

VA(0x0056fea0, 0x1FA)
MAC_ADDRESS(0x166c88, 0xc0)
OD_ADDRESS(0x660330, 0x81)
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

VA(0x005700a0, 0x121)
MAC_ADDRESS(0x166d48, 0xac)
OD_ADDRESS(0x6603e0, 0x7c)
void type_artifact_quest::save(TAbstractFile* file)
{
    write_uchar(file, m_artifacts.size());
    for (unsigned int i = 0; i < m_artifacts.size(); i++)
        write_short(file, m_artifacts[i]);

    type_quest::save(file);
}

VA(0x005701d0, 0x199)
MAC_ADDRESS(0x166df4, 0x160)
OD_ADDRESS(0x660480, 0x143)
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

VA_COMPGEN(0x00570370, 0x21, SCALAR_DELETING_DTOR, type_creature_quest)

VA_COMPGEN(0x005703a0, 0xD7, IMPLICIT_DTOR, type_creature_quest)
MAC_COMPGEN_ADDRESS(0x16b3b8, 0x98, IMPLICIT_DTOR, type_creature_quest)

MAC_ADDRESS(0x166f54, 0x84)
type_creature_quest::type_creature_quest(bool seerHut)
    : type_quest(seerHut)
{
}

VA(0x00570480, 0x55)
MAC_ADDRESS(0x166fe0, 0x100)
OD_ADDRESS(0x660790, 0x7b)
int type_creature_quest::AI_cost(int player) const
{
    int total = 0;

    for (unsigned i = 0; i < m_types.size(); ++i)
        total += akCreatureTypeTraits[m_types[i]].AI_value * m_counts[i];
    return total;
}

VA(0x005704e0, 0x1A7)
MAC_ADDRESS(0x1670e0, 0x12c)
OD_ADDRESS(0x660830, 0x140)
std::string type_creature_quest::get_goal_text() const
{
    std::string requirement;
    std::vector<std::string> requirements;
    for (unsigned i = 0; i < m_types.size(); ++i) {
        requirement = format_string(
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
            m_counts[i], GetArmyName(m_types[i], m_counts[i]));
        requirements.push_back(requirement);
    }
    return joinTextList(requirements);
}

VA(0x00570690, 0xCF)
MAC_ADDRESS(0x16720c, 0xc0)
std::string type_creature_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         get_goal_text().c_str());
}

MAC_ADDRESS(0x1672cc, 0x8)
type_quest_type type_creature_quest::get_type() const
{
    return eQuestBringCreatures;
}

VA(0x00570760, 0x60)
MAC_ADDRESS(0x1672d4, 0xa4)
OD_ADDRESS(0x660aa0, 0x87)
bool type_creature_quest::can_complete_quest(const hero* currentHero)
{
    if (m_types.size() == 0)
        return false;
    for (unsigned i = 0; i < m_types.size(); ++i)
        if (currentHero->heroArmy.get_creature_total(m_types[i]) < m_counts[i])
            return false;
    return true;
}

VA(0x005707c0, 0xB3)
MAC_ADDRESS(0x167378, 0xc0)
OD_ADDRESS(0x660b50, 0x10b)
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
VA(0x00570880, 0x2F8)
MAC_ADDRESS(0x167438, 0x28c)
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
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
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
VA(0x00570b80, 0x2D5)
MAC_ADDRESS(0x1676c4, 0x2b8)
OD_ADDRESS(0x661010, 0x2fc)
void type_creature_quest::do_proposal_dialog()
{
    std::string text;
    std::vector<std::string> requirements;
    std::vector<type_dialog_resource> dialogResources;
    type_dialog_resource resource;

    for (unsigned i = 0; i < m_types.size(); ++i) {
        text = format_string(
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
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

VA(0x00570e60, 0x208)
MAC_ADDRESS(0x16797c, 0x138)
OD_ADDRESS(0x6613d0, 0x8c)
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

VA(0x00571070, 0x20A)
MAC_ADDRESS(0x167ab4, 0x134)
OD_ADDRESS(0x661480, 0x8d)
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
VA(0x00571280, 0x137)
MAC_ADDRESS(0x167be8, 0xe4)
OD_ADDRESS(0x661530, 0x9a)
void type_creature_quest::save(TAbstractFile* file)
{
    write_uchar(file, m_types.size());
    for (unsigned int i = 0; i < m_types.size(); i++) {
        write_ushort(file, m_types[i]);
        write_ulong(file, m_counts[i]);
    }

    type_quest::save(file);
}

VA(0x005713c0, 0x16A)
MAC_ADDRESS(0x167ccc, 0x118)
void type_creature_quest::update()
{
    if (m_completionText.length() == 0) {
        std::string requirement = get_goal_text();
        std::string text = get_quest_text().m_completionFormat;
        m_completionText = format_string(text.c_str(),
                                       requirement.c_str());
    }
}

VA_COMPGEN(0x00571530, 0x21, SCALAR_DELETING_DTOR, type_experience_quest)

MAC_ADDRESS(0x167de4, 0x4c)
type_resource_quest::type_resource_quest(bool seerHut)
    : type_quest(seerHut)
{
    memset(m_resources, 0, sizeof(m_resources));
}

VA(0x00571560, 0x12)
MAC_ADDRESS(0x167e30, 0x2c)
OD_ADDRESS(0x6617d0, 0x28)
int type_resource_quest::AI_cost(int player) const
{
    return AI_resource_cost(player, m_resources);
}

MAC_COMPGEN_ADDRESS(0x16b358, 0x60, IMPLICIT_DTOR, type_resource_quest)

VA(0x00571580, 0x15A)
MAC_ADDRESS(0x167e5c, 0xe0)
std::string type_resource_quest::get_goal_text() const
{
    std::vector<std::string> requirements;
    std::string requirement;
    for (int i = 0; i <= GOLD; i++) {
        if (m_resources[i] <= 0)
            continue;
        requirement = format_string(
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
            m_resources[i], gResourceNames[i]);
        requirements.push_back(requirement);
    }
    return joinTextList(requirements);
}

VA(0x005716e0, 0xCF)
MAC_ADDRESS(0x167f3c, 0xc0)
std::string type_resource_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         get_goal_text().c_str());
}

MAC_ADDRESS(0x167ffc, 0x8)
type_quest_type type_resource_quest::get_type() const
{
    return eQuestBringResources;
}

// Check the owner's entire treasury before taking any resources.
VA(0x005717b0, 0x4B)
MAC_ADDRESS(0x168004, 0xf0)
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

VA(0x00571800, 0x3D)
MAC_ADDRESS(0x1680f4, 0x94)
void type_resource_quest::complete_quest(hero* currentHero)
{
    int owner = currentHero->playerOwner;
    long* playerResource = gpGame->player[owner].resources;
    for (int i = 0; i <= GOLD; i++)
        playerResource[i] -= m_resources[i];
}

VA(0x00571840, 0x29D)
MAC_ADDRESS(0x168188, 0x234)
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
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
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
VA(0x00571ae0, 0x9A)
MAC_ADDRESS(0x1683bc, 0xb4)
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
//
// Evidence: Windows uses one transfer. Mac swaps each word.
VA(0x00571b80, 0x29)
MAC_ADDRESS(0x168470, 0x80)
OD_ADDRESS(0x661f70, 0x39)
void type_resource_quest::read(TAbstractFile* file, int version)
{
    file->read(m_resources, sizeof(m_resources));
    type_quest::read(file, version);
}

VA(0x00571bb0, 0x25)
MAC_ADDRESS(0x1684f0, 0x78)
OD_ADDRESS(0x661fc0, 0x35)
void type_resource_quest::read_definition(TAbstractFile* file)
{
    file->read(m_resources, sizeof(m_resources));
    type_quest::read_definition(file);
}

VA(0x00571be0, 0xD7)
MAC_ADDRESS(0x168568, 0x78)
OD_ADDRESS(0x662010, 0x35)
void type_resource_quest::save(TAbstractFile* file)
{
    file->write(m_resources, sizeof(m_resources));

    type_quest::save(file);
}

VA(0x00571cc0, 0x23E)
MAC_ADDRESS(0x1685e0, 0x1e0)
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
            DATA_COMPGEN(0x006778a4, resourceQuantityFormat, "%d %s"),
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

MAC_ADDRESS(0x1687c0, 0x40)
type_be_hero_quest::type_be_hero_quest(bool seerHut)
    : type_quest(seerHut), m_requiredHero(eHeroNone)
{
}

VA(0x00571f00, 0x19)
MAC_ADDRESS(0x168800, 0x18)
OD_ADDRESS(0x6623d0, 0x26)
bool type_be_hero_quest::can_complete_quest(const hero* currentHero)
{
    return currentHero->id == m_requiredHero;
}

MAC_COMPGEN_ADDRESS(0x16b2f8, 0x60, IMPLICIT_DTOR, type_be_hero_quest)

VA(0x00571f20, 0x99)
MAC_ADDRESS(0x168818, 0x74)
void type_be_hero_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

VA(0x00571fc0, 0x95)
MAC_ADDRESS(0x16888c, 0x74)
void type_be_hero_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

VA(0x00572060, 0xF2)
MAC_ADDRESS(0x168900, 0x54)
OD_ADDRESS(0x662560, 0x49)
std::string type_be_hero_quest::get_goal_text() const
{
    return gpGame->GetHero(m_requiredHero)->name;
}

VA(0x00572160, 0x8B)
MAC_ADDRESS(0x168954, 0xc8)
OD_ADDRESS(0x6625c0, 0x5c)
std::string type_be_hero_quest::get_rollover_text() const
{
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         gpGame->GetHero(m_requiredHero)->name);
}

VA(0x005721f0, 0x06)
MAC_ADDRESS(0x168a1c, 0x8)
type_quest_type type_be_hero_quest::get_type() const
{
    return eQuestBeASpecificHero;
}

VA(0x00572200, 0x30)
MAC_ADDRESS(0x168a24, 0x7c)
OD_ADDRESS(0x662660, 0x3a)
void type_be_hero_quest::read(TAbstractFile* file, int version)
{
    m_requiredHero = THeroID(read_short(file));
    type_quest::read(file, version);
}

VA(0x00572230, 0x31)
MAC_ADDRESS(0x168aa0, 0x64)
void type_be_hero_quest::read_definition(TAbstractFile* file)
{
    m_requiredHero = THeroID(read_uchar(file));
    type_quest::read_definition(file);
}

// Evidence: Mac writes a short before the common data. On Windows
// this folds with the level quest's writer.
MAC_ADDRESS(0x168b04, 0x68)
void type_be_hero_quest::save(TAbstractFile* file)
{
    write_short(file, m_requiredHero);
    type_quest::save(file);
}

VA(0x00572270, 0x276)
MAC_ADDRESS(0x168b6c, 0x184)
OD_ADDRESS(0x662750, 0x175)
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

MAC_ADDRESS(0x168cf0, 0x40)
type_belong_to_player_quest::type_belong_to_player_quest(bool seerHut)
    : type_quest(seerHut), m_requiredOwner(0)
{
}

VA(0x005724f0, 0x1A)
MAC_ADDRESS(0x168d30, 0x1c)
OD_ADDRESS(0x662a00, 0x27)
bool type_belong_to_player_quest::can_complete_quest(const hero* currentHero)
{
    return currentHero->playerOwner == m_requiredOwner;
}

MAC_COMPGEN_ADDRESS(0x16b298, 0x60, IMPLICIT_DTOR, type_belong_to_player_quest)

VA(0x00572510, 0x99)
MAC_ADDRESS(0x168d4c, 0x74)
void type_belong_to_player_quest::do_progress_dialog(const hero* currentHero)
{
    NormalDialog(get_progress_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

VA(0x005725b0, 0x95)
MAC_ADDRESS(0x168dc0, 0x74)
void type_belong_to_player_quest::do_proposal_dialog()
{
    NormalDialog(get_proposal_text().c_str(), NORMAL_DIALOG_DEFAULT);
}

VA(0x00572650, 0x20)
MAC_ADDRESS(0x168e34, 0x24)
OD_ADDRESS(0x662b90, 0x34)
std::string type_belong_to_player_quest::get_goal_text() const
{
    return std::string();
}

VA(0x00572670, 0x19D)
MAC_ADDRESS(0x168e58, 0xb4)
OD_ADDRESS(0x662be0, 0xc4)
std::string type_belong_to_player_quest::get_rollover_text() const
{
    // Evidence: Mac lowercases a stack buffer. Windows transforms
    // the string in place here and in update.
    std::string requirement = gColors[m_requiredOwner];
    std::transform(requirement.begin(), requirement.end(),
                   requirement.begin(), ::tolower);
    return format_string(get_quest_text().m_descriptionFormat.c_str(),
                         requirement.c_str());
}

VA(0x00572810, 0x06)
MAC_ADDRESS(0x168f0c, 0x8)
type_quest_type type_belong_to_player_quest::get_type() const
{
    return eQuestBelongToASpecificPlayer;
}

VA(0x00572820, 0x35)
MAC_ADDRESS(0x168f14, 0x74)
OD_ADDRESS(0x662d00, 0x3c)
void type_belong_to_player_quest::read(TAbstractFile* file, int version)
{
    m_requiredOwner = read_uchar(file);
    type_quest::read(file, version);
}

MAC_ADDRESS(0x168f88, 0x64)
void type_belong_to_player_quest::read_definition(TAbstractFile* file)
{
    m_requiredOwner = read_uchar(file);
    type_quest::read_definition(file);
}

VA(0x00572860, 0xE0)
MAC_ADDRESS(0x168fec, 0x64)
OD_ADDRESS(0x662da0, 0x34)
void type_belong_to_player_quest::save(TAbstractFile* file)
{
    write_uchar(file, m_requiredOwner);
    type_quest::save(file);
}

VA(0x00572940, 0x204)
MAC_ADDRESS(0x169050, 0x168)
OD_ADDRESS(0x662df0, 0x1ac)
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

VA(0x00572b50, 0xD)
MAC_ADDRESS(0x1691b8, 0x10)
OD_ADDRESS(0x663010, 0x26)
type_quest_guard::type_quest_guard()
{
    m_quest = NULL;
    playerInfo = 0;
}

// Expiration leaves the guard in place. A first visit can lead
// straight from the proposal to the offer to pass. Declining keeps
// the visit recorded and the quest available.
VA(0x00572b60, 0x1FE)
MAC_ADDRESS(0x1691c8, 0x250)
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

VA(0x00572d60, 0xE0)
MAC_ADDRESS(0x16943c, 0xc8)
OD_ADDRESS(0x663300, 0x9f)
std::string type_quest_guard::get_log_text() const
{
    return format_string(
        m_quest->get_quest_text().m_questLogFormat.c_str(),
        m_quest->get_goal_text().c_str());
}

VA(0x00572e40, 0x1FF)
MAC_ADDRESS(0x169504, 0x110)
std::string type_quest_guard::get_right_click_text(int player) const
{
    std::string text;
    text = gQuickViewText[QUEST_GUARD];

    if (has_quest(player)) {
        text += DATA_COMPGEN(0x006603b0, questGuardQuickInfoSeparator, "\n\n");
        text += m_quest->get_rollover_text();
    }

    return text;
}

VA(0x00573040, 0x1FF)
MAC_ADDRESS(0x169614, 0x110)
std::string type_quest_guard::get_rollover_text(int player) const
{
    std::string text;
    text = gQuickViewText[QUEST_GUARD];

    if (has_quest(player)) {
        text += DATA_COMPGEN(0x00660330, questGuardRolloverSeparator, " ");
        text += m_quest->get_rollover_text();
    }

    return text;
}

VA(0x00573240, 0x23C)
MAC_ADDRESS(0x169724, 0x194)
OD_ADDRESS(0x6635f0, 0x2f4)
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
//
// Evidence: the return value of the last read happens to remain in
// EAX. NewfullMap ignores it. A named visited byte plus an explicit
// read count changes the Windows frame.
VA(0x00573480, 0x52)
MAC_ADDRESS(0x1698b8, 0xb4)
void type_quest_guard::load(TAbstractFile* infile, int saveVersion)
{
    int questType = read_uchar(infile);
    m_quest = createQuest(questType, false);
    if (m_quest)
        m_quest->read(infile, saveVersion);
    playerInfo = read_uchar(infile);
}

VA(0x005734e0, 0x3B)
MAC_ADDRESS(0x16996c, 0x80)
void type_quest_guard::read_definition(TAbstractFile* infile)
{
    int questType = read_uchar(infile);
    m_quest = createQuest(questType, false);
    if (m_quest)
        m_quest->read_definition(infile);
}

VA(0x00573520, 0x5E)
MAC_ADDRESS(0x1699ec, 0xd8)
OD_ADDRESS(0x663ab0, 0x6f)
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

// Evidence: SoD 0x663b4f and Mac 0x169ad8 clear both inherited
// fields again after base construction. Windows and Mac keep this
// constructor out of line between guard save and reward valuation.
VA(0x00573580, 0x13)
DC_ADDRESS(0x0f4b38, 0x2a)
MAC_ADDRESS(0x169ac4, 0x48)
OD_ADDRESS(0x663b40, 0x46)
DC_LOC(108, 2)  // seerhut.h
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
VA(0x005735a0, 0xC3)
MAC_ADDRESS(0x169b0c, 0xf0)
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
//
// Evidence: Dreamcast calls this TSeerHut::DoSeerEvent. SoD
// 0x663cc5..0x663d6d and Mac 0x169bfc draw the empty-hut text here. Both
// call the reward methods directly.
// Dreamcast used separate dialog helpers for the single-artifact hut.
VA(0x00573670, 0x400)
DC_ADDRESS(0x12d0e4, 0x74)
MAC_ADDRESS(0x169bfc, 0x2d4)
DC_LOC(148, 29)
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

VA(0x00573a70, 0x210)
MAC_ADDRESS(0x169ed0, 0x268)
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

// Evidence: the Dreamcast switch belongs to TSeerHut. Complete
// calls the separate reward object five bytes into the hut.
VA(0x00573c80, 0x290)
MAC_ADDRESS(0x16a138, 0x290)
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

VA(0x00573f10, 0xBC)
MAC_ADDRESS(0x16a3c8, 0xfc)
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

MAC_ADDRESS(0x16a4c4, 0xc4)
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

VA(0x00573fd0, 0x91)
DC_ADDRESS(0x12d8c0, 0x22)
MAC_ADDRESS(0x16a588, 0x13c)  // MAC_ABSTRACTION_FROM(tokens1:c67872b5021d,99.0506): the braced staging scalars are the inline scalar writers (Windows byte-identical); CodeWarrior gives the expanded helper's local a different stack slot.
OD_ADDRESS(0x664940, 0xa9)
DC_LOC(526, 4)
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

VA(0x00574070, 0x138)
MAC_ADDRESS(0x16a6c4, 0x108)
OD_ADDRESS(0x664a20, 0xc2)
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
VA(0x005741b0, 0x22C)
MAC_ADDRESS(0x16a7cc, 0x150)
std::string TSeerHut::get_rollover_text(int player) const
{
    if (!PlayerHasInfo(static_cast<unsigned char>(player)))
        return gQuickViewText[SEER];

    std::string text;
    text = format_string(
        (*GameText)[GENERAL_TEXT_SEER_HUT_NAME_FORMAT],
        GetName());

    if (m_quest) {
        text += DATA_COMPGEN(0x00660330, seerHutRolloverSeparator, " ");
        text += m_quest->get_rollover_text();
    }

    return text;
}

VA(0x005743e0, 0x22C)
MAC_ADDRESS(0x16a91c, 0x150)
std::string TSeerHut::get_right_click_text(int player) const
{
    if (!PlayerHasInfo(static_cast<unsigned char>(player)))
        return gQuickViewText[SEER];

    std::string text;
    text = format_string(
        (*GameText)[GENERAL_TEXT_SEER_HUT_NAME_FORMAT],
        GetName());

    if (m_quest) {
        text += DATA_COMPGEN(0x006603b0, seerHutQuickInfoSeparator, "\n\n");
        text += m_quest->get_rollover_text();
    }

    return text;
}

// Evidence: Mac keeps this helper immediately before the hut reader.
// Windows inlines its only call. The Chinese SoD jump to 0x664e60
// establishes external linkage and supports the inferred name.
MAC_ADDRESS(0x16aa6c, 0x7c)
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
VA(0x00574610, 0x480)
MAC_ADDRESS(0x16aae8, 0x534)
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
    //
    // Evidence: 0x574a27 subtracts the number of earlier huts and
    // divides by the remainder. Dreamcast used a fixed 0..47 picker.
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
//
// Evidence: Dreamcast 0x266a and 0x2654 give the old field order.
// Chinese SoD 0x665470 reads the artifact separately from the reward.
VA(0x00574A90, 0x24A)
DC_ADDRESS(0x12d8e4, 0x40)
MAC_ADDRESS(0x16b01c, 0x27c)
OD_ADDRESS(0x665470, 0x1d0)
DC_LOC(535, 4)
void TSeerHut::load(TAbstractFile* infile, int saveVersion)
{
    if (saveVersion < SAVE_FORMAT_EXTENDED_AB) {
        TArtifact questArtifact;
        infile->read(&questArtifact, sizeof(questArtifact));
        infile->read(&m_reward, sizeof(m_reward));
        bool questCompleted = read_uchar(infile) != 0;
        CompletedByPlayer = read_uchar(infile);
        playerInfo = read_uchar(infile);
        read_uchar(infile);  // Dreamcast's playerGivenQuest, dropped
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

VA_COMPGEN(0x00574d10, 0x120, BASIC_STRING_CONCAT, char)

VA_COMPGEN(0x004b7080, 0x56, SCALAR_DELETING_DTOR, basic_string)

VA_COMPGEN(0x004af840, 0x29, VECTOR_UFILL, string)

VA_COMPGEN(0x004af350, 0x183, VECTOR_INSERT_SINGLE, string)

VA_COMPGEN(0x004af500, 0x4D, VECTOR_DESTROY, string)

VA_COMPGEN(0x004af800, 0x38, VECTOR_UCOPY, string)

VA_COMPGEN(0x004af870, 0x154, STD_FILL, string)

VA_COMPGEN(0x004af9d0, 0x165, STD_COPY_BACKWARD, string)
