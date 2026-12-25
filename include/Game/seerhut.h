#ifndef HOMM3_SEERHUT_H
#define HOMM3_SEERHUT_H

#include "va.h"

#include <string>
#include <vector>

#include "armygrp.h"
#include "artifact.h"
#include "mapcell.h"
#include "primaryskill.h"
#include "quest.h"
#include "seerrewardtype.h"

// Seer huts and quest guards use the same nine quest kinds. The
// map keeps their quests together for updates and defeat reports.
//
// Evidence: the first field of each derived class follows the 64-byte
// type_quest at +0x40. SoD emits all nine constructors in seerhut.cpp.
class type_experience_quest : public type_quest {
public:
    int m_requiredLevel;  // +0x40

    type_experience_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual std::string get_goal_text() const;
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
};

// The four signed bytes are attack, defense, power and knowledge,
// in that order. Zero means no requirement for that skill.
class type_skill_quest : public type_quest {
public:
    char m_requiredSkills[kNumPrimarySkills];  // +0x40

    type_skill_quest(bool seerHut);

protected:
    // Evidence: both protected signatures fit the Chinese SoD jumps
    // with the same const char array (QBD) at 0x65e080 and 0x65e4e0.
    std::string get_skill_string(const char skills[kNumPrimarySkills]) const;
    void do_dialog(const char* text, const char skills[kNumPrimarySkills]);

public:
    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_goal_text() const;
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
};

class type_defeat_hero_quest : public type_quest {
public:
    int m_mapIdentifier;  // +0x40, target object in the map file
    int m_targetHero;     // +0x44, hero index or -1 if unresolved
    int m_satisfiedMask;  // +0x48, one bit per player

    type_defeat_hero_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void hero_defeated(THeroID heroId, int player);
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual std::string get_goal_text() const;
    virtual void update();
};

class type_monster_quest : public type_quest {
public:
    int m_mapIdentifier;   // +0x40, target object in the map file
    type_point m_position; // +0x44, resolved by find_monster
    int m_creatureType;    // +0x48, the guarding monster's creature type
    int m_defeatedBy;      // +0x4c, -1 until some player kills it

    type_monster_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual void monster_defeated(type_point where, int player);
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual std::string get_goal_text() const;
    virtual void update();
};

// The hero must hand in all the listed artifacts together.
class type_artifact_quest : public type_quest {
public:
    std::vector<TArtifact> m_artifacts;  // +0x40

    type_artifact_quest(bool seerHut);
    type_artifact_quest(TArtifact artifact, int textVariant);

    virtual int AI_cost(int player) const;
    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void complete_quest(hero* currentHero);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_goal_text() const;
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);

protected:
    void do_dialog(const char* text, const std::vector<TArtifact>& artifacts);
};

// m_counts[i] and m_types[i] describe one requested stack.
class type_creature_quest : public type_quest {
public:
    std::vector<int> m_counts;             // +0x40

    std::vector<TCreatureType> m_types;    // +0x50

    type_creature_quest(bool seerHut);

    virtual int AI_cost(int player) const;
    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void complete_quest(hero* currentHero);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_goal_text() const;
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
};

// All seven resource amounts come from the player's treasury.
class type_resource_quest : public type_quest {
public:
    int m_resources[NUM_RESOURCES];  // +0x40

    type_resource_quest(bool seerHut);

    virtual int AI_cost(int player) const;
    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void complete_quest(hero* currentHero);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_goal_text() const;
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual std::string get_rollover_text() const;
    virtual void update();
};

class type_be_hero_quest : public type_quest {
public:
    THeroID m_requiredHero;  // +0x40

    type_be_hero_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void save(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual std::string get_rollover_text() const;
    virtual std::string get_goal_text() const;
    virtual void update();
};

class type_belong_to_player_quest : public type_quest {
public:
    int m_requiredOwner;  // +0x40

    type_belong_to_player_quest(bool seerHut);

    virtual bool can_complete_quest(const hero* currentHero);
    virtual type_quest_type get_type() const;
    virtual std::string get_goal_text() const;
    virtual std::string get_rollover_text() const;
    virtual void read(TAbstractFile* file, int version);
    virtual void read_definition(TAbstractFile* file);
    virtual void do_progress_dialog(const hero* currentHero);
    virtual void do_proposal_dialog();
    virtual void save(TAbstractFile* file);
    virtual void update();
};

bool InitializeSeerHutText();

// GetName indexes this list by the name assigned at map load.
extern const std::vector<std::string>& g_seerHutNameList;

// The last four bytes of each record hold a quantity, skill bonus
// or troop count. The latter two occupy only part of that word.
//
// Evidence: Dreamcast 0x7184, 0x7186 and 0x7189 give the three
// eight-byte records. The Windows map reader stores the skill bonus
// in the low byte and the troop count in the low sixteen bits.
struct TSeerResourceReward {
    EGameResource resType;
    int resQty;
};
SIZE(TSeerResourceReward, 8);

struct TSeerPrimarySkillReward {
    TPrimarySkill skillType;
    int bonus : 8;
};
SIZE(TSeerPrimarySkillReward, 8);

struct TCreatureStack {
    TCreatureType Creature;
    int numTroops : 16;
};
SIZE(TCreatureStack, 8);

#pragma pack(push, 1)

// NewfullMap owns the quests. A guard marks each player's first
// visit in playerInfo and clears its pointer on completion.
//
// Evidence: the map walks guards in five-byte steps. The Chinese
// SoD jumps for the constructor, readers, writer, event, three text
// methods and three tests support type_quest_guard. The older
// Dreamcast name for has_quest is QuestActiveforPlayer.
class type_quest_guard {
protected:
    type_quest* m_quest;

    unsigned char playerInfo;

public:
    type_quest_guard();
    // Evidence: the SoD map readers call 0x5a3f30 twice, once to
    // test for a quest and once to add it to the map's list.
    type_quest* get_quest() const { return m_quest; }
    void do_event(hero* currentHero, bool humanPlayer,
                 NewmapCell* eventCell, type_point point);
    void read_definition(TAbstractFile* infile);
    std::string get_right_click_text(int player) const;
    std::string get_rollover_text(int player) const;
    std::string get_log_text() const;
    void save(TAbstractFile* outfile);
    // A quest with a blank log format stays off the quest log.
    bool has_log_text() const
    {
        return m_quest && !m_quest->get_quest_text().m_questLogFormat.empty();
    }

    // Evidence: Dreamcast calls this TSeerHut::QuestActiveforPlayer. Its
    // hut takes a byte. All six SoD calls to 0x41f4c0 pass an int, narrowed
    // only in PlayerHasInfo.
    DC_ADDRESS(0x003250, 0x22)
    DC_LOC(112, 2)
    bool has_quest(const int playerNum) const
    {
        return PlayerHasInfo(playerNum) && m_quest;
    }

    // Evidence: Dreamcast calls this TSeerHut::PlayerHasInfo. SoD 0x41f520
    // serves quest guards too.
    DC_ADDRESS(0x02021c, 0x26)
    DC_LOC(117, 3)
    bool PlayerHasInfo(const unsigned char playerNum) const
    {
        return (playerInfo & (1 << playerNum)) != 0;
    }

    void load(TAbstractFile* infile, int saveVersion);
};
SIZE(type_quest_guard, 0x5);

// Seers and Pandora's Boxes cap the hero's total after a mana reward.
const int REWARD_MANA_CAP = 999;

// The reward always takes twelve bytes in a saved game, even for
// no reward. Only the alternative selected by RewardType is valid.
//
// Evidence: SoD 0x664940 writes the last twelve bytes of the earlier
// Dreamcast TSeerData layout (0x266a). The old leading artifact
// requirement has moved to the quest.
struct TSeerData {
    TSeerRewardType RewardType;
    union {
        int ExperienceBonus;
        int ManaBonus;
        int MoraleBonus : 8;
        int LuckBonus : 8;
        TSeerResourceReward ResourceReward;
        TSeerPrimarySkillReward PrimarySkillReward;
        SecondarySkillData SecondarySkillReward;  // Desired mastery.
        TArtifact ArtifactReward;
        SpellID SpellReward;
        TCreatureStack CreatureReward;
    };

    int get_AI_value(const hero* currentHero) const;
    void GiveReward(hero* current_hero, bool human_player);
    int GetRewardExtra(const hero* this_hero);
    EGameResource GetRewardType();
};
SIZE(TSeerData, 0xc);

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
//
// Evidence: SoD 0x663b4f and Mac 0x169ad8 construct the guard first
// and initialize the reward at +5. A member is inferred. Casting to
// a second base adds an absent null check in save and load. A write
// starting at RewardType cannot distinguish the two layouts.
class TSeerHut : public type_quest_guard {
    friend class NewfullMap;  // load and save

    TSeerData m_reward;
    char NameIndex;

    // Carried through from old saves. A completed hut now has a
    // null quest pointer, whatever this byte contains.
    unsigned char CompletedByPlayer;

public:
    TSeerHut();
    // Evidence: the Chinese SoD jump fits do_event. The older
    // Dreamcast DoSeerEvent handles only the artifact quest.
    void do_event(hero* current_hero, bool human_player);
    int get_AI_value(const hero* currentHero) const;
    void read_definition(TAbstractFile* infile);
    // Evidence: the Chinese SoD jumps at 0x664940 and 0x665470
    // support public void methods for both save and load.
    void load(TAbstractFile* infile, int saveVersion);
    void save(TAbstractFile* outfile);

    std::string get_rollover_text(int player) const;
    std::string get_right_click_text(int player) const;
    std::string get_log_text() const;

    DC_ADDRESS(0x020244, 0x1c)
    DC_LOC(121, 1)
    const char* GetName() const
    {
        return g_seerHutNameList[NameIndex].c_str();
    }

    // Evidence: the old Dreamcast GetQuestArtifactName at 0x20260
    // read a single ID at offset zero. The quest's get_goal_text
    // now lists all required artifacts at 0x56f5f0.
};
SIZE(TSeerHut, 0x13);

#pragma pack(pop)

#endif  // HOMM3_SEERHUT_H
