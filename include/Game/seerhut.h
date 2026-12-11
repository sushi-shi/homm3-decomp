// seerhut.h - canonical retail quest-guard and seer-hut layouts.
#ifndef HOMM3_SEERHUT_H
#define HOMM3_SEERHUT_H

#include "va.h"

#include <string>
#include <vector>

#include "primaryskill.h"
#include "quest.h"
#include "seerrewardtype.h"

// E:\gamedcs\seerhut.cpp:50.
bool InitializeSeerHutText();

class hero;
class NewmapCell;
struct type_point;

// Complete's seer-hut name table replaced Dreamcast's const-char pointer
// array with Dinkumware strings; TSeerHut::GetName keeps the shared header
// accessor boundary over the revised storage.
extern std::vector<std::string>& g_seerHutNameList;

#pragma pack(push, 1)

// Retail's constructor family and NewfullMap vector walks prove the packed
// five-byte guard record: a quest pointer followed by the visited-player mask.
class TAbstractFile;

class TQuestGuard {
public:
    type_quest* m_quest;

    // The visited-player mask, spelled as the seer hut's native playerInfo
    // that playerHasInfo mirrors.
    unsigned char playerInfo;

    // readObject (0x502e00) retains constructor 0x572b50 on its quest-guard
    // local. This Complete-only class has no DC inline declaration; keep
    // one ordinary constructor definition in seerhut.cpp.
    TQuestGuard();
    // loadQuestGuardList (0x4fd950) needs one more root inline candidate
    // than its two subscripts and push_back supply, at the quest read.
    // Inferred accessor; the original name is unknown.
    type_quest* getQuest() const { return m_quest; }
    void doEvent(hero* currentHero, bool humanPlayer,
                 NewmapCell* eventCell, type_point point);
    void read(TAbstractFile* infile);
    std::string getQuickInfoText(int player);
    std::string getRolloverText(int player);
    std::string getQuestLogText();
    int save(TAbstractFile* outfile);
    // Complete retains the Dreamcast TSeerHut predicate on its quest-guard
    // record. DoQuestLog proves that its final two tests are the
    // visited-player bit followed by a fresh quest-pointer read.
    // Its bool interface follows that native predicate; this Complete-only
    // class has no independent Dreamcast public name.
    bool questActiveforPlayer(
        const unsigned char playerNum) const
    {
        return m_quest
            && m_quest->questTexts().m_questLogFormat.length()
            && playerHasInfo(playerNum)
            && m_quest;
    }
    // Complete's guard uses the same packed visit mask and byte argument as
    // TSeerHut::PlayerHasInfo (DC seerhut.h:117). The quick-info/rollover
    // pair and enterTrigger expand this predicate over the guard's +4 byte.
    bool playerHasInfo(const unsigned char playerNum) const
    {
        return (playerInfo & (1 << playerNum)) != 0;
    }
    void load(TAbstractFile* infile, int saveVersion);
};
SIZE(TQuestGuard, 0x5);

// Bytes +5..+0x10 of TSeerHut. The constructor initializes the common type
// word; the remaining eight bytes are the selected reward's payload.
struct TSeerReward {
public:
    int m_rewardType;
    union {
        int m_experience;
        int m_mana;
        int m_artifact;
        int m_spell;
        // Dreamcast's MoraleBonus / LuckBonus bit-fields share this byte;
        // the reward type says which.
        struct {
            signed int m_bonus : 8;
        } m_moraleLuck;
        // Dreamcast's SecondarySkillData {type, level}: the mastery the
        // reward raises the skill to, not an increment.
        struct {
            int m_skillType;
            int m_level;
        } m_secondarySkill;
        struct {
            int m_resourceType;
            int m_quantity;
        } m_resource;
        struct {
            int m_skillType;
            signed int m_bonus : 8;
        } m_primarySkill;
        struct {
            int m_creatureType;
            signed int m_count : 16;
            signed int : 16;
        } m_creature;
    } m_value;

    TSeerReward() : m_rewardType(0) {}
    int getValue(const hero* currentHero);
    void giveReward(hero* currentHero, bool humanPlayer);
    int getRewardExtra(const hero* thisHero);
    int getRewardType();

};
SIZE(TSeerReward, 0xc);

struct TSeerData {
    type_quest* m_quest;              // Prior role: quest.
    unsigned char playerInfo;        // Dreamcast TSeerHut::playerInfo.
    TSeerReward m_reward;            // Prior role: reward.
};
SIZE(TSeerData, 0x11);

// Retail indexes NewfullMap::SeerHutList with a 0x13 stride. Preserve the
// Dreamcast-proven private TSeerData base with the revised Complete payload.
class TSeerHut : private TSeerData {
public:
    // readObject's SEER arm tests the private base's quest pointer before
    // registering the deserialized record in the +0xb0 pool.
    friend class NewfullMap;

private:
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
    // DC TSeerHut::SetRandomName (seerhut.cpp:139) survives as this static
    // member declaration. Complete defines no body: TSeerHut::read writes
    // its revised name selection in place (see src/Game/seerhut.cpp). Removing
    // the declaration shifts C1 handles in its 64 includers (army::do_attack
    // 99.9616 -> 99.9232%, armyGroup::get_morale_description byte movement).
    static void SetRandomName(TSeerHut& thisHut);
    // Dreamcast supplies the surviving public name/signature; retail's
    // Complete-era body replaces the monolith with the virtual quest family.
    void DoSeerEvent(hero* current_hero, bool human_player);

private:
    // Dreamcast preserves this private source boundary. Complete replaces
    // the VMU-era text lookup inside it, but retail expands the revised body
    // into DoSeerEvent's no-quest arm.
    void DoEmptyDialog();
    // Dreamcast's next private helper owns the completion dialog and reward
    // application. Complete revises both models and shares the accepted human
    // reward tail with the AI arm, superseding this older event boundary.
    void DoCompletionDialog(hero* current_hero, bool human_player);
    // Dreamcast proves this nested no-local switch helper as the first call
    // made by DoCompletionDialog. Complete owns the operation on TSeerReward;
    // this older boundary forwards to that canonical helper.
    int GetRewardType();

public:
    int getValue(hero* currentHero);
    void read(TAbstractFile* infile);

private:
    void load(TAbstractFile* infile, int saveVersion);

public:
    std::string getRolloverText(int player) const;
    std::string getQuickInfoText(int player) const;
    std::string getSeerLogText();

    // Complete adds the live quest and quest-log text tests; both consumers
    // reload the quest after the visit test because the virtual text access
    // can change the hut.
    DC_ADDRESS(0x003250, 0x22)
    DC_LOC(112, 2)
    bool QuestActiveforPlayer(
        const unsigned char playerNum) const
    {
        return m_quest
            && m_quest->questTexts().m_questLogFormat.length()
            && PlayerHasInfo(playerNum)
            && m_quest;
    }

    DC_ADDRESS(0x02021c, 0x26)
    DC_LOC(117, 3)
    bool PlayerHasInfo(const unsigned char playerNum) const
    {
        return (playerInfo & (1 << playerNum)) != 0;
    }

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

private:
    // 0x573fd0, the SeerHutList twin of TQuestGuard::save and reached the
    // same way from NewfullMap::Save. Declared separately because the
    // seer and guard records each own their serialization interface.
    int save(TAbstractFile* outfile);
};
SIZE(TSeerHut, 0x13);

#pragma pack(pop)

#endif  // HOMM3_SEERHUT_H
