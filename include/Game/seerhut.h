#ifndef HOMM3_SEERHUT_H
#define HOMM3_SEERHUT_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "armygrp.h"
#include "artifact.h"
#include "mapcell.h"
#include "primaryskill.h"
#include "quest.h"
#include "seerrewardtype.h"

// Seer huts and quest guards use the same nine quest kinds. The
// map keeps their quests together for updates and defeat reports.
class type_experience_quest : public type_quest {
public:
    i32 m_requiredLevel;

    type_experience_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual std::string get_goal_text() const;
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
    virtual std::string fill(const std::string& format) const;
};

// The four signed bytes are attack, defense, power and knowledge,
// in that order. Zero means no requirement for that skill.
class type_skill_quest : public type_quest {
public:
    char m_requiredSkills[kNumPrimarySkills];

    type_skill_quest(bool seerHut);

protected:
    std::string get_skill_string(const char skills[kNumPrimarySkills]) const;
    void do_dialog(const char* text, const char skills[kNumPrimarySkills]);

public:
    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_goal_text() const;
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
    virtual std::string fill(const std::string& format) const;
};

class type_defeat_hero_quest : public type_quest {
public:
    i32 m_mapIdentifier;  // target object in the map file
    THeroID m_targetHero; // eHeroNone if unresolved
    i32 m_satisfiedMask;  // one bit per player

    type_defeat_hero_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void hero_defeated(THeroID heroId, i32 player);
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual std::string get_goal_text() const;
    virtual void update();
    virtual std::string fill(const std::string& format) const;
};

class type_monster_quest : public type_quest {
public:
    i32 m_mapIdentifier;   // target object in the map file
    type_point m_position; // resolved by find_monster
    TCreatureType m_creatureType;
    i32 m_defeatedBy;      // -1 until some player kills it

    type_monster_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual void monster_defeated(type_point where, i32 player);
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual std::string get_goal_text() const;
    virtual void update();
    virtual std::string fill(const std::string& format) const;
};

// The hero must hand in all the listed artifacts together.
class type_artifact_quest : public type_quest {
public:
    std::vector<TArtifact> m_artifacts;

    type_artifact_quest(bool seerHut);
    type_artifact_quest(TArtifact artifact, i32 textVariant);

    virtual i32 AI_cost(i32 player) const;
    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void complete_quest(hero* currentHero);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_goal_text() const;
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
    virtual std::string fill(const std::string& format) const;
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);

protected:
    void do_dialog(const char* text, const std::vector<TArtifact>& artifacts);
};

// m_counts[i] and m_types[i] describe one requested stack.
class type_creature_quest : public type_quest {
public:
    std::vector<i32> m_counts;

    std::vector<TCreatureType> m_types;

    type_creature_quest(bool seerHut);

    virtual i32 AI_cost(i32 player) const;
    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void complete_quest(hero* currentHero);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_goal_text() const;
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
    virtual std::string fill(const std::string& format) const;
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);
};

// All seven resource amounts come from the player's treasury.
class type_resource_quest : public type_quest {
public:
    i32 m_resources[NUM_RESOURCES];

    type_resource_quest(bool seerHut);

    virtual i32 AI_cost(i32 player) const;
    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void complete_quest(hero* currentHero);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_goal_text() const;
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
    virtual std::string fill(const std::string& format) const;
};

class type_be_hero_quest : public type_quest {
public:
    THeroID m_requiredHero;

    type_be_hero_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_rollover_text() const;
    virtual std::string get_goal_text() const;
    virtual void update();
    virtual std::string fill(const std::string& format) const;
};

class type_belong_to_player_quest : public type_quest {
public:
    i32 m_requiredOwner;

    type_belong_to_player_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual std::string get_goal_text() const;
    virtual std::string get_rollover_text() const;
    virtual void read(TAbstractFile* file, i32 version);
    virtual void read_definition(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual void save(TAbstractFile* file);
    virtual void update();
    virtual std::string fill(const std::string& format) const;
};

bool InitializeSeerHutText();

// GetName indexes this list by the name assigned at map load.
extern const std::vector<std::string>& g_seerHutNameList;

// The last four bytes of each record hold a quantity, skill bonus
// or troop count. The latter two occupy only part of that word.
struct TSeerResourceReward {
    EGameResource resType;
    i32 resQty;
};

struct TSeerPrimarySkillReward {
    TPrimarySkill skillType;
    i32 bonus : 8;
};

struct TCreatureStack {
    TCreatureType Creature;
    i32 numTroops : 16;
};

#pragma pack(push, 1)

// NewfullMap owns the quests. A guard marks each player's first
// visit in playerInfo and clears its pointer on completion.
class type_quest_guard {
protected:
    type_quest* m_quest;

    u8 playerInfo;

public:
    type_quest_guard();
    type_quest* get_quest() const { return m_quest; }
    void do_event(hero* currentHero, bool humanPlayer,
                 NewmapCell* eventCell, type_point point);
    void read_definition(TAbstractFile* infile);
    std::string get_right_click_text(i32 player) const;
    std::string get_rollover_text(i32 player) const;
    std::string get_log_text() const;
    void save(TAbstractFile* outfile);
    // A quest with a blank log format stays off the quest log.
    bool has_log_text() const
    {
        return m_quest && !m_quest->get_quest_text().m_questLogFormat.empty();
    }

    bool has_quest(const i32 playerNum) const
    {
        return PlayerHasInfo(playerNum) && m_quest;
    }

    bool PlayerHasInfo(const u8 playerNum) const
    {
        return (playerInfo & (1 << playerNum)) != 0;
    }

    void load(TAbstractFile* infile, i32 saveVersion);
};

// Seers and Pandora's Boxes cap the hero's total after a mana reward.
const i32 REWARD_MANA_CAP = 999;

// The reward always takes twelve bytes in a saved game, even for
// no reward. Only the alternative selected by RewardType is valid.
struct TSeerData {
    TSeerRewardType RewardType;
    union {
        i32 ExperienceBonus;
        i32 ManaBonus;
        i32 MoraleBonus : 8;
        i32 LuckBonus : 8;
        TSeerResourceReward ResourceReward;
        TSeerPrimarySkillReward PrimarySkillReward;
        SecondarySkillData SecondarySkillReward;  // Desired mastery.
        TArtifact ArtifactReward;
        SpellID SpellReward;
        TCreatureStack CreatureReward;
    };

    i32 get_AI_value(const hero* currentHero) const;
    void GiveReward(hero* current_hero, bool human_player);
    i32 GetRewardExtra(const hero* this_hero);
    EGameResource GetRewardType();
};

// The hut extends a five-byte guard. Windows stores it in 19 bytes.
// The top row gives byte offsets and the bottom row gives sizes.
//
//       0          4         5           17        18         19
//       | quest *  | visits  | reward    | name    | completed |
//       |     4    |    1    |    12     |    1    |     1     |
//       +---- guard base ----+-----------+---------+-----------+
//
// In a save, the quest is written by value. The three trailing bytes
// follow the reward in the order completed, visits, name.
class TSeerHut : public type_quest_guard {
    friend class NewfullMap;  // load and save

    TSeerData m_reward;
    char NameIndex;

    // Carried through from old saves. A completed hut now has a
    // null quest pointer, whatever this byte contains.
    u8 CompletedByPlayer;

public:
    TSeerHut();
    void do_event(hero* current_hero, bool human_player);
    i32 get_AI_value(const hero* currentHero) const;
    void read_definition(TAbstractFile* infile);
    void load(TAbstractFile* infile, i32 saveVersion);
    void save(TAbstractFile* outfile);

    std::string get_rollover_text(i32 player) const;
    std::string get_right_click_text(i32 player) const;
    std::string get_log_text() const;

    const char* GetName() const
    {
        return g_seerHutNameList[NameIndex].c_str();
    }
};

#pragma pack(pop)

#endif
