// seerhut.h - canonical retail quest-guard and seer-hut layouts.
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

// Seer huts and quest guards construct the same nine quest kinds.
// Each extends the 0x40-byte base by its own payload. SoD emits their
// constructors in seerhut.cpp and game.cpp calls only the base interface.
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

// Quest type 2. The payload is four bytes read as one block by both
// deserializers - the four primary skills, in the h3m order. They are
// SIGNED: slot 2 widens each one with `movsx`, exactly as hero::stats is
// read everywhere else.
class type_skill_quest : public type_quest {
public:
    char m_requiredSkills[kNumPrimarySkills];  // +0x40

    type_skill_quest(bool seerHut);

protected:
    // Both protected signatures fit the Chinese jumps with the same
    // const char array (QBD). See SoD 0x65e080 and 0x65e4e0.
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

// Quest type 5: the artifacts the hero must hand over. The vector at +0x40
// is a real VC6 Dinkumware std::vector - the `_First == 0 ? 0 : _Last -
// _First` guard its own size() carries is visible in every body that walks
// it, and _First/_Last sit at +0x44/+0x48, which puts the 16-byte container
// exactly at the +0x40 payload slot every other leaf uses.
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

// Quest type 6: parallel creature-type and creature-count vectors.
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

// Quest type 7: seven resource amounts, read as one 0x1c-byte block.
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
    int m_requiredHero;  // +0x40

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

// E:\gamedcs\seerhut.cpp:50.
bool InitializeSeerHutText();

class hero;

// Complete's seer-hut name table replaced Dreamcast's const-char pointer
// array with Dinkumware strings; TSeerHut::GetName keeps the shared header
// accessor boundary over the revised storage.
extern const std::vector<std::string>& g_seerHutNameList;

// Dreamcast 0x7184, 0x7186 and 0x7189 give the three eight-byte reward
// records. Both Windows readers load a signed byte for the primary
// skill bonus and store the troop count in the low sixteen bits.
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

// Retail's constructor family and NewfullMap vector walks prove the packed
// five-byte guard record: a quest pointer followed by the visited-player mask.
//
// Evidence for the names: SoD 3.1's incremental jump table puts the
// constructor, load, save, do_event, get_quest, get_log_text,
// get_rollover_text, get_right_click_text, has_log_text, has_quest and
// PlayerHasInfo of type_quest_guard each inside its jump's bucket bounds
// (3372, 1256, 983, 3530, 4856, 3011, 3256, 4279, 638, 3698, 2185), where
// the TQuestGuard spellings miss all but PlayerHasInfo. Dreamcast's older
// TSeerHut spells has_quest QuestActiveforPlayer.
class TAbstractFile;

class type_quest_guard {
protected:
    type_quest* m_quest;

    // The seer hut and the guard share the visited-player mask.
    unsigned char playerInfo;

public:
    // readObject (0x502e00) retains constructor 0x572b50 on its quest-guard
    // local. This Complete-only class has no DC inline declaration; keep
    // one ordinary constructor definition in seerhut.cpp.
    type_quest_guard();
    // SoD 3.1's two map readers test get_quest() and call it again
    // for push_back (0x5aad85/91, 0x5aae25/31). All four calls reach
    // 0x5a3f30, also used by the savegame loaders and enter_trigger.
    type_quest* get_quest() const { return m_quest; }
    void do_event(hero* currentHero, bool humanPlayer,
                 NewmapCell* eventCell, type_point point);
    void read_definition(TAbstractFile* infile);
    std::string get_right_click_text(int player) const;
    std::string get_rollover_text(int player) const;
    std::string get_log_text() const;
    void save(TAbstractFile* outfile);
    // Both loops in UpdateQuestLogButton and DoQuestLog call the same
    // pair in SoD 3.1. The first (0x41f3c0) tests the log format with
    // string::empty. The second (0x41f4c0) rechecks the pointer after
    // PlayerHasInfo (0x41f520), just as the Mac code does at 0x3714.
    bool has_log_text() const
    {
        return m_quest && !m_quest->get_quest_text().m_questLogFormat.empty();
    }

    // Dreamcast's TSeerHut took a byte. All six SoD 3.1 calls to the new
    // shared guard method (0x41f4c0) pass a full player index. It narrows
    // the index when calling PlayerHasInfo, before the shift (Mac 0x169558).
    DC_ADDRESS(0x003250, 0x22)
    DC_LOC(112, 2)
    bool has_quest(const int playerNum) const
    {
        return PlayerHasInfo(playerNum) && m_quest;
    }

    DC_ADDRESS(0x02021c, 0x26)
    DC_LOC(117, 3)
    bool PlayerHasInfo(const unsigned char playerNum) const
    {
        return (playerInfo & (1 << playerNum)) != 0;
    }

    void load(TAbstractFile* infile, int saveVersion);
};
SIZE(type_quest_guard, 0x5);

// SoD 0x664940 saves the twelve bytes following the quest guard. The
// object is Dreamcast's TSeerData (0x266a) without its leading QuestArtifact.
// Quest requirements now belong to type_quest. The ten reward alternatives
// retain their original types. The morale and luck bit fields overlap.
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

// SoD 0x663b4f and Mac 0x169ad8 construct type_quest_guard at +0 and
// initialize the reward at +5. The member is inferred. Casting this to
// Dreamcast's private TSeerData base at +5 adds a null check absent from
// save and both load paths. Starting at RewardType also fits the transfers,
// but neither build distinguishes a second base from a member that way.
class TSeerHut : public type_quest_guard {
    friend class NewfullMap;  // load and save

    TSeerData m_reward;
    char NameIndex;

    // DC save 0x12d8c0 writes the old object in member order. Retail load
    // 0x574a90's version<28 arm reads artifact + reward, then preserves
    // this second legacy byte at +0x12 (store 0x574b01). The surrounding
    // bytes retain QuestCompleted/playerInfo/Type/NameIndex ordering.
    // Complete retains this byte through save/load even
    // though completion behavior now belongs to the quest object.
    unsigned char CompletedByPlayer;

public:
    // E:\gamedcs\SeerHut.h:108; the body is out of line in seerhut.cpp.
    TSeerHut();
    // Dreamcast's older build has this public signature as DoSeerEvent;
    // retail's Complete-era body replaces the monolith with the virtual
    // quest family.
    //
    // Evidence: the SoD jump fits do_event.
    void do_event(hero* current_hero, bool human_player);
    int get_AI_value(const hero* currentHero) const;
    void read_definition(TAbstractFile* infile);
    // The savegame pair, reached from NewfullMap::Load and NewfullMap::Save
    // like the guard's; the writer returns nothing.
    //
    // Evidence: both names fit the Chinese SoD 3.1 debug build's jump table
    // only as public members, the writer only returning void
    // (?save@TSeerHut@@QAEXPAVTAbstractFile@@@Z bucket 3851 at 0x664940,
    // ?load@TSeerHut@@QAEXPAVTAbstractFile@@H@Z 4281 at 0x665470); its body
    // ends on the last scalar write.
    void load(TAbstractFile* infile, int saveVersion);
    void save(TAbstractFile* outfile);

    std::string get_rollover_text(int player) const;
    std::string get_right_click_text(int player) const;
    std::string get_log_text() const;

    // The signed NameIndex load, 16-byte vector
    // stride and c_str() fallback.
    DC_ADDRESS(0x020244, 0x1c)
    DC_LOC(121, 1)
    const char* GetName() const
    {
        return g_seerHutNameList[NameIndex].c_str();
    }

    // DC GetQuestArtifactName (SeerHut.h:123, 0x20260) looked up the one
    // artifact ID at this+0. Complete stores type_quest* there instead:
    // artifact quests own a vector and getRequirementText (0x56f5f0)
    // joins all required artifact names. This old single-artifact API was
    // replaced by the virtual quest description used by 0x5741b0/0x5743e0.
};
SIZE(TSeerHut, 0x13);

#pragma pack(pop)

#endif  // HOMM3_SEERHUT_H
