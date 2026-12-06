#ifndef HOMM3_CUSTOMCAMPAIGN_H
#define HOMM3_CUSTOMCAMPAIGN_H

#include <string>
#include <string.h>
#include <vector>

#include "campaignmusic.h"
#include "hero.h"
#include "campaignbrief.h"

class CMapHeaderData;
class TAbstractFile;

// Complete's per-scenario campaign progress record. The name and return type
// survive in the independently located HD GetCurrentScenario signature. The
// two four-byte tail fields complete the same cross-build record instead of
// leaving source-visible state as anonymous padding.
struct CampaignScenarioInfo {
public:
    bool m_completed;
    int m_days;
    int m_score;
    int m_index;
    int m_completeOrder;

    CampaignScenarioInfo()
        : m_completed(false), m_days(0), m_score(0), m_index(-1), m_completeOrder(0)
    {
    }
    void read(TAbstractFile* infile);
    void write(TAbstractFile* outfile) const;
};

// Its init/set/constructor helpers and InitCampaignMapTraits populated that fixed
// table. Complete's 0x7c-byte SCampaign instead owns dynamic hero/artifact pools
// and CampaignScenarioInfo progress records; ScenarioStruct::read loads
// per-scenario retention flags and crossover artifact masks from the campaign
// file. The fixed-table helpers have no storage-compatible desktop owner.
// Complete's SCampaign::completeCurrentMap owns the dynamic scenario record,
// completion order and crossover pools, and is called directly by oldmain. These
// retired interfaces are recorded individually in config/source/dc_only.tsv.

// The campaign ordinal, SCampaign::iCurrentCampaign. TCampaignWindow
// selects a built-in campaign by its index into campaignwindow.cpp's
// campaignMapNames, and the members are named after those files:
// Restoration of Erathia's seven (0..6), Armageddon's Blade's six (7..12)
// and Shadow of Death's seven (13..19), the split TCampaignWindow's pages
// and the save list's version icons follow.
// t_custom_campaign_window::acceptSelection selects a campaign file of the
// player's as CAMPAIGN_CUSTOM (saves before version 36 stored it as 13,
// which SCampaign::load moves), and the constructor's CAMPAIGN_NONE is no
// campaign.
enum ECampaignOrdinal {
    CAMPAIGN_GOOD1 = 0,
    CAMPAIGN_GOOD2 = 1,
    CAMPAIGN_NEUTRAL1 = 2,
    CAMPAIGN_GOOD3 = 3,
    CAMPAIGN_EVIL1 = 4,
    CAMPAIGN_EVIL2 = 5,
    CAMPAIGN_SECRET1 = 6,
    CAMPAIGN_AB = 7,
    CAMPAIGN_BLOOD = 8,
    CAMPAIGN_SLAYER = 9,
    CAMPAIGN_FESTIVAL = 10,
    CAMPAIGN_FOOL = 11,
    CAMPAIGN_FIRE = 12,
    CAMPAIGN_CRAG = 13,
    CAMPAIGN_YOG = 14,
    CAMPAIGN_GEM = 15,
    CAMPAIGN_GELU = 16,
    CAMPAIGN_SANDRO = 17,
    CAMPAIGN_FINAL = 18,
    CAMPAIGN_SECRET = 19,
    CAMPAIGN_CUSTOM = 20,
    CAMPAIGN_NONE = 21
};

class SCampaign {
public:
    enum {
        // A custom campaign's ordinal in saves before version 36, which
        // load moves to CAMPAIGN_CUSTOM.
        PRE36_CAMPAIGN_REMAP_SOURCE = 13,
        // ApplyBriefingChoice's two alignment-choice sites: the third map
        // of campaigns 0 and 4 rewrites setup.alignment[2].
        ALIGNMENT_CHOICE_CAMPAIGN_A = CAMPAIGN_GOOD1,
        ALIGNMENT_CHOICE_CAMPAIGN_B = CAMPAIGN_EVIL1,
        ALIGNMENT_CHOICE_MAP = 2,
        BRIEFING_CHOICE_FIRST = 0,
        BRIEFING_CHOICE_SECOND = 1,
        // Both starting-hero paths in Dragon's Blood add five to Mutare's level.
        MUTARE_START_LEVEL_BONUS = 5
    };
    typedef CampaignScenarioInfo MapScore;
    unsigned char bIsCheater;
    unsigned char bSecretActive;
    signed char iCurMap;
    // The alignment gaps after currentMap, crossoverArrayIndex and
    // campaignCompleted are deliberately IMPLICIT.
    int iCurrentCampaign;
    int NumMapRegions;
    signed char m_crossoverArrayIndex;
    int briefing_choice;
    // And a std::string rather than the char[0x10] this was: the
    // memberwise assignment in TCampaignWindow's constructor drives the
    // slot through basic_string::assign(that, 0, npos) and the temporary's
    // teardown ends on basic_string::_Tidy(true) against it. Same 0x10
    // width, so nothing after it moves.
    std::string CampaignFilename;
    std::string getCampaignFileName() const;
    unsigned char bCampaignCompleted[21];
    unsigned char isCampaignCompleted(int campaign) const
    {
        return bCampaignCompleted[campaign];
    }

private:
    // The carry-over hero pools and the artifact pools.
    std::vector<std::vector<hero> > carryover_pool;
    std::vector<std::vector<type_artifact> > carryover_artifact;

public:
    // The campaign/map pair test the campaign code repeats.
    bool isCurrentScenario(int campaign, int map) const
    {
        return iCurrentCampaign == campaign && iCurMap == map;
    }
    // Campaign methods own the outer vectors; scenario handoff accesses one
    // pool.
    std::vector<hero>& getCrossoverHeroes(int pool)
    {
        return carryover_pool[pool];
    }
    std::vector<type_artifact>& getCrossoverArtifacts(int pool)
    {
        return carryover_artifact[pool];
    }

    std::vector<MapScore> m_mapScores;

public:
    // The fourth assignable sub-object.
    std::vector<int> assigned_carryover;
    SCampaign();
    void selectCampaign(int campaignIndex, const char* filename);
    void playScenarioPrologue(TCampaignBrief::CampaignHeaderStruct* header);
    void completeCurrentMap(const TCampaignBrief::CampaignHeaderStruct* header);
    // Completion and pruning only query the supplied campaign header.
    void pruneCrossoverHeroes(const TCampaignBrief::CampaignHeaderStruct* header);
    int findLatestCrossoverScenario(int slot);
    void playScenarioEpilogue(TCampaignBrief::CampaignHeaderStruct* header);
    void applyBriefingChoice(int option);
    void DoPreLoadCustomization();
    bool CampaignComplete();
    int GetDifficulty() const;
    int get_score() const;
    int get_total_time() const;
    hero* findCrossoverHero(int heroId);
    void save(TAbstractFile* outfile);
    void load(TAbstractFile* infile, int saveVersion);

    CampaignScenarioInfo* getCurrentScenario()
    {
        return &m_mapScores[iCurMap];
    }

private:
    // Final serialized field of load; operates solely on this campaign's
    // assigned-hero list.
    void readAssignedHeroes(TAbstractFile* infile, int count);
};

// The eight campaign start bonuses.
class TAbstractFile;

class t_start_bonus {
public:
    virtual ~t_start_bonus();
    virtual bool usesBitmapIcon() const = 0;
    virtual const char* getIconResourceName() const = 0;
    virtual int getIconIndex() const = 0;
    virtual std::string getText() const = 0;
    virtual void apply(int whichPlayer) const = 0;
    virtual void read(TAbstractFile* file) = 0;
    // Only the building bonus overrides it, where the town remaps the
    // building index.
    virtual void setTown(int town);
};

// Spell: the hero id it is granted to and the spell. Read takes a SIGNED word then an unsigned byte.
class t_start_spell_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const { return m_spell; }
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    int m_spell;
};

// The scroll shares the spell's whole surface except the description and the apply, which is what puts its Read, icon name and
// icon frame at the SAME addresses in both vftables.
class t_start_spell_scroll_bonus : public t_start_spell_bonus {
public:
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
};

// Creature: hero, creature type and count, all three read as words - the first two signed, the count unsigned.
class t_start_creature_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    int m_creature;

    int m_count;
};

// Building: the only bonus whose Read fills ONE field; the town arrives later through SetTown, which is also where the
// building index is remapped.
class t_start_building_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const { return 0; }
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);
    virtual void setTown(int town);

    int m_town;
    int m_building;
};

// Artifact: hero and artifact, both signed words.
class t_start_artifact_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const { return m_artifact; }
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    int m_artifact;
};

// Primary skills: a signed word hero id and then the four skill deltas read as raw bytes straight into the object.
class t_start_primary_skill_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    char m_skills[kNumPrimarySkills];
};

// Secondary skill: a signed word hero id, then the skill and its mastery as unsigned bytes.
class t_start_secondary_skill_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_hero;

    int m_skill;
    int m_level;
};

// Resource: a SIGNED byte selector and a full dword amount.
class t_start_resource_bonus : public t_start_bonus {
public:
    virtual bool usesBitmapIcon() const;
    virtual const char* getIconResourceName() const;
    virtual int getIconIndex() const;
    virtual std::string getText() const;
    virtual void apply(int whichPlayer) const;
    virtual void read(TAbstractFile* file);

    int m_resource;

    int m_amount;
};

class t_scenario_start_options {
public:
    // UpdateBonusIcons centres the frames when there are two choices.
    enum EChoiceCount {
        CHOICE_COUNT_PAIR = 2
    };
    virtual ~t_scenario_start_options();
    virtual bool usesBitmapIcon(int which) const = 0;
    virtual int getCount() const = 0;
    // The briefing passes the campaign being played (gpGame->sCampaign, an
    // SCampaign) here; only the crossover option reads it.
    virtual const char* getIconResourceName(void* activeCampaign, int which) const = 0;
    virtual int getIconIndex(int which) const = 0;
    // These queries only read the scenario in every concrete override.
    virtual int getCrossoverPoolIndex(const TCampaignBrief::ScenarioStruct* scenario, int which) const;
    // The briefing passes the campaign file's header (a
    // CampaignHeaderStruct) here; the crossover option reopens its map.
    virtual std::string getText(void* campaignHeader, int which) const = 0;
    virtual int getStartingHeroId(int which) const;
    virtual int getPlayer(int which) const = 0;
    virtual void read(TAbstractFile* file) = 0;
    // The slot takes one argument this option never reads, and both
    // sibling options answer it with the shared do-nothing.
    virtual void apply(void* scenario) = 0;
    virtual void setTown(CMapHeaderData* header) = 0;
    // Every prerequisite scenario the record marks must already be
    // completed in gpGame->campaign.mapScores.
    virtual bool canUseCrossoverPool(const TCampaignBrief::ScenarioStruct* scenario, int value) const;
};

// Their header bodies serve briefing and campaign callers.
inline int TCampaignBrief::ScenarioStruct::getStartOptionCount() const
{
    return m_options->getCount();
}

inline int TCampaignBrief::ScenarioStruct::getStartOptionPlayer(int choice) const
{
    return m_options->getPlayer(choice);
}

// The player at +4 and the bonus list at +8.
class t_bonus_options : public t_scenario_start_options {
public:
    virtual ~t_bonus_options();
    virtual bool usesBitmapIcon(int which) const;
    virtual int getCount() const;
    virtual const char* getIconResourceName(void* activeCampaign, int which) const;
    virtual int getIconIndex(int which) const;
    virtual std::string getText(void* campaignHeader, int which) const;
    virtual int getPlayer(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void apply(void* scenario);
    virtual void setTown(CMapHeaderData* header);

    int m_player;
    std::vector<t_start_bonus*> m_bonuses;
};

// The scenario's OTHER two starting-options records, both 0x14 bytes and
// both one std::vector at +4 behind the shared 13-slot base. The type byte
// ScenarioStruct::Read switches on picks between the three: 1 is the bonus
// list above, 2 the crossover-hero choices and 3 the starting-hero choices.
// Names are role inventions.

// One crossover choice: the player position the carry-over pool is handed
// to, and the scenario whose mapScores row names that pool. Both are one
// byte in the file and every consumer sign-extends them.
struct TCampaignCrossoverChoice {
    signed char m_player;
    signed char m_scenario;
};

class t_crossover_options : public t_scenario_start_options {
public:
    hero* getFirstCrossoverHero(SCampaign* campaign, int which) const;
    virtual bool usesBitmapIcon(int which) const;
    virtual int getCount() const;
    virtual const char* getIconResourceName(void* activeCampaign, int which) const;
    virtual int getIconIndex(int which) const { return 0; }
    virtual int getCrossoverPoolIndex(const TCampaignBrief::ScenarioStruct* scenario, int which) const;
    virtual std::string getText(void* campaignHeader, int which) const;
    virtual int getPlayer(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void apply(void* scenario) {}
    virtual void setTown(CMapHeaderData* header) {}
    virtual bool canUseCrossoverPool(const TCampaignBrief::ScenarioStruct* scenario, int value) const;

    std::vector<TCampaignCrossoverChoice> m_choices;

private:
    int getCrossoverSlot(SCampaign& campaign, int which) const;
};

// One starting-hero choice: the player position and the hero id, both read
// as a signed byte and a signed word but held as ints - GetPlayer reads the
// element at stride 8 and slot 7 the dword behind it.
struct TCampaignHeroChoice {
    int m_player;
    int m_hero;
};

// ScenarioStruct::Read calls the default implicit constructor.
class t_start_hero_options : public t_scenario_start_options {
public:
    virtual bool usesBitmapIcon(int which) const;
    virtual int getCount() const;
    virtual const char* getIconResourceName(void* activeCampaign, int which) const;
    virtual int getIconIndex(int which) const { return 0; }
    virtual std::string getText(void* campaignHeader, int which) const;
    virtual int getStartingHeroId(int which) const;
    virtual int getPlayer(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void apply(void* scenario) {}
    virtual void setTown(CMapHeaderData* header) {}

    std::vector<TCampaignHeroChoice> m_choices;
};

// The starting-options type byte ScenarioStruct::Read switches on. Zero
// (and anything past three) leaves the scenario without a record at all.

// The building bonus's two per-town tables, both indexed with the town
// as the outer row. This one's definition (customcampaign.cpp) carries
// the town-type outer bound.
extern const char* g_campaignBuildingIconNames[][MAX_BUILDING_TYPE];

hero* getCampaignBonusHero(int heroSelector, int whichPlayer);

#endif
