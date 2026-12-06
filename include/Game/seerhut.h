#ifndef HOMM3_SEERHUT_H
#define HOMM3_SEERHUT_H

#include <string>
#include <vector>

#include "primaryskill.h"
#include "quest.h"
#include "seerrewardtype.h"

bool InitializeSeerHutText();

class hero;
class NewmapCell;
struct type_point;

extern std::vector<std::string>& g_seerHutNameList;

#pragma pack(push, 1)

class TAbstractFile;

class TQuestGuard {
public:
    type_quest* m_quest;

    unsigned char m_visitedPlayers;

    TQuestGuard();
    type_quest* getQuest() const { return m_quest; }
    void doEvent(hero* currentHero, bool humanPlayer,
                 NewmapCell* eventCell, type_point point);
    void read(TAbstractFile* infile);
    std::string getQuickInfoText(int player);
    std::string getRolloverText(int player);
    std::string getQuestLogText();
    int save(TAbstractFile* outfile);
    bool questActiveforPlayer(
        const unsigned char playerNum) const
    {
        return m_quest
            && m_quest->questTexts().m_text4.length()
            && playerHasInfo(playerNum)
            && m_quest;
    }
    // Complete's guard uses the same packed visit mask and byte argument as
    // TSeerHut::PlayerHasInfo.
    bool playerHasInfo(const unsigned char playerNum) const
    {
        return (m_visitedPlayers & (1 << playerNum)) != 0;
    }
    void load(TAbstractFile* infile, int saveVersion);
};

// The constructor initializes the common type word; the remaining eight
// bytes are the selected reward's payload.
struct TSeerReward {
public:
    int m_rewardType;
    union {
        int m_experience;
        int m_mana;
        int m_artifact;
        int m_spell;
        struct {
            signed int m_bonus : 8;
        } m_signedLow;
        struct {
            int m_skillType;
            int m_bonus;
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

struct TSeerData {
    type_quest* m_quest;
    unsigned char m_visitedPlayers;
    TSeerReward m_reward;
};

class TSeerHut : private TSeerData {
public:
    friend class NewfullMap;

private:
    char NameIndex;

    unsigned char CompletedByPlayer;

public:
    TSeerHut();
    static void SetRandomName(TSeerHut& thisHut);
    void DoSeerEvent(hero* current_hero, bool human_player);

private:
    void DoEmptyDialog();
    // Complete revises both models and shares the accepted human reward tail
    // with the AI arm, superseding this older event boundary.
    void DoCompletionDialog(hero* current_hero, bool human_player);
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

    bool QuestActiveforPlayer(
        const unsigned char playerNum) const
    {
        return m_quest
            && m_quest->questTexts().m_text4.length()
            && PlayerHasInfo(playerNum)
            && m_quest;
    }

    bool PlayerHasInfo(const unsigned char playerNum) const
    {
        return (m_visitedPlayers & (1 << playerNum)) != 0;
    }

    // The signed NameIndex load, 16-byte vector
    // stride and c_str() fallback.
    const char* GetName() const
    {
        return g_seerHutNameList[NameIndex].c_str();
    }

private:
    // Declared separately because the seer and guard records each own
    // their serialization interface.
    int save(TAbstractFile* outfile);
};

#pragma pack(pop)

#endif
