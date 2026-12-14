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
    void read(TAbstractFile* infile);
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
        return m_quest && !m_quest->questTexts().m_questLogFormat.empty();
    }

    // Dreamcast's TSeerHut took a byte. All six SoD 3.1 calls to the new
    // shared guard method (0x41f4c0) pass a full player index. It narrows
    // the index when calling PlayerHasInfo, before the shift (Mac 0x169558).
    // Original: TSeerHut::QuestActiveforPlayer. Dreamcast's older class.
    DC_ADDRESS(0x003250, 0x22)
    DC_LOC(112, 2)
    bool has_quest(const int playerNum) const
    {
        return PlayerHasInfo(playerNum) && m_quest;
    }

    // Original: TSeerHut::PlayerHasInfo. Dreamcast's older class.
    DC_ADDRESS(0x02021c, 0x26)
    DC_LOC(117, 3)
    bool PlayerHasInfo(const unsigned char playerNum) const
    {
        return (playerInfo & (1 << playerNum)) != 0;
    }

    void load(TAbstractFile* infile, int saveVersion);
};
SIZE(type_quest_guard, 0x5);

// Bytes +5..+0x10 of TSeerHut. The hut initializes the common type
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

    int getValue(const hero* currentHero);
    void giveReward(hero* currentHero, bool humanPlayer);
    int getRewardExtra(const hero* thisHero);
    int getRewardType();

};
SIZE(TSeerReward, 0xc);

// Complete replaces Dreamcast's private TSeerData base. Both SoD 3.1
// (0x663b4f) and Mac (0x169ad8) call the type_quest_guard constructor on this,
// then initialize the reward at +5. Both classes use the same getter,
// visit mask and quest-log predicates.
class TSeerHut : public type_quest_guard {
    friend class NewfullMap;  // load and save

    TSeerReward m_reward;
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
    // Dreamcast declaration (dc 0x12d158). The Windows source writes the
    // empty-hut line in place in DoSeerEvent's no-quest arm: SoD 3.1 /Od and
    // Mac have no separate body.
    void DoEmptyDialog();
    // Dreamcast declarations. Complete handles the offer in DoSeerEvent
    // and reads the reward type through TSeerReward::getRewardType.
    void DoCompletionDialog(hero* current_hero, bool human_player);
    int GetRewardType();

public:
    int getValue(hero* currentHero);
    void read(TAbstractFile* infile);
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
