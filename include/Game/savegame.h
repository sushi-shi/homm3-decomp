// Save slots and campaign progress.
#ifndef HOMM3_SAVEGAME_H
#define HOMM3_SAVEGAME_H

#include <bitset>
#include <string>
#include <string.h>
#include <vector>

#include "hero.h"
#include "playercount.h"
#include "town.h"

#include "gzfile.h"

// The setup screen keeps the filename and directory separately.
// A save stores the full path in a single fixed-size field.
enum EGamePathSize {
    GAME_FILENAME_SIZE = 251,
    GAME_DIRECTORY_SIZE = 100,
    GAME_PATH_SIZE = GAME_FILENAME_SIZE + GAME_DIRECTORY_SIZE
};

// The save version covers the player, hero and campaign records.
// The embedded map has its own format number.
//
//   version    16..18   19..24   25..30       31..39        40..42
//   product     RoE      gap       AB     Shadow of Death   in file
//
// The header reader and the file list both reject versions 19 through 24.
// Some revisions change several independent records at once.
#define SAVE_FORMAT_FIRST_ROE 16
#define SAVE_FORMAT_LAST_ROE 18

#define SAVE_FORMAT_FIRST_AB 25
#define SAVE_FORMAT_SECRET_CAMPAIGN 26
#define SAVE_FORMAT_MAX_HERO_LEVEL 27
// Version 28 widens town masks, stores troop permissions per garrison
// and adds variable-length campaign and quest records.
#define SAVE_FORMAT_EXTENDED_AB 28
#define SAVE_FORMAT_DISABLED_SKILLS 29
#define SAVE_FORMAT_LAST_AB 30

#define SAVE_FORMAT_FIRST_SOD 31
#define SAVE_FORMAT_ALL_MONOLITH_POOLS 32
#define SAVE_FORMAT_LOCKED_SLOTS 32
#define SAVE_FORMAT_FULL_ARTIFACT_TABLES 34
#define SAVE_FORMAT_BOAT_FIELDS_RESTORED 35
#define SAVE_FORMAT_EXPANDED_CAMPAIGN_LIST 36
#define SAVE_FORMAT_DEFEAT_MASK_RESTORED 36
#define SAVE_FORMAT_OFFERED_COMBINATIONS 37
#define SAVE_FORMAT_PRODUCT_FIELD 40
#define SAVE_FORMAT_GRAIL_FINDER 41
#define SAVE_FORMAT_TIMED_EVENT_HUMANS 42

// The number of human players determines the .GM1, .GM2, etc. suffix
// for ordinary saves.
extern int giNumHumanPlayers;

// Loading a save restores these player flags for the selection window.
extern int g_wasHuman[kNumPlayers];

class CMapHeaderData;
class NewSMapHeader;
struct t_hero_placeholder;
class TAbstractFile;
class t_scenario;
class t_campaign_header;

// The save puts the completion order before the pool index.
// Each takes one byte in the file and four in memory.
//
//   field       completed    days   score   order   pool
//   file byte       0        1..4   5..8      9      10
//   memory byte     0        4..7   8..11   16..19  12..15
//
// Evidence: HD's GetCurrentScenario supplies the record name.
// Windows uses a 0x14-byte stride.
struct t_scenario_state {
public:
    bool m_completed;
    int m_days;
    int m_score;
    int m_index;
    int m_completeOrder;

    t_scenario_state();
    void read(TAbstractFile* infile);
    void write(TAbstractFile* outfile);
};
SIZE(t_scenario_state, 0x14);

// Built-in campaigns follow the file order in campaignMapNames, with
// seven from Restoration of Erathia, six from Armageddon's Blade and
// seven from Shadow of Death. Custom campaigns share one slot.
//
// Evidence: The ordinal names are inferred from the file names.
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

class t_campaign_state {
public:
    enum {
        // A custom campaign's ordinal in saves before version 36, which
        // load moves to CAMPAIGN_CUSTOM.
        PRE36_CUSTOM_CAMPAIGN = 13,
        PRE36_CAMPAIGN_COUNT = PRE36_CUSTOM_CAMPAIGN + 1,
        // Good1 and Evil1 set the third player's town on their third map.
        ALIGNMENT_PLAYER = 2,
        BRIEFING_CHOICE_NONE = -1,
        BRIEFING_CHOICE_FIRST = 0,
        BRIEFING_CHOICE_SECOND = 1,
        // Both starting-hero paths in Dragon's Blood add five to Mutare's level.
        MUTARE_START_LEVEL_BONUS = 5
    };
    bool bIsCheater;
    unsigned char bSecretActive;
    // Evidence: Dreamcast declares char. Windows sign-extends the scenario number
    // and DoCampaignWindow distinguishes signed char from plain char.
    signed char iCurMap;
    int iCurrentCampaign;
    int NumMapRegions;
    signed char m_crossoverArrayIndex;
    int briefing_choice;
    // Evidence: TCampaignWindow copies and destroys the string at +0x14.
    // Its generated copy skips alignment gaps throughout this record.
    std::string CampaignFilename;
    // Evidence: SoD 0x4a5df0 emits this with the briefing's other header getters.
    VA(0x0045a3e0, 0x134)
    MAC_ADDRESS(0x06774c, 0x24)
    std::string get_file_name() const { return CampaignFilename; }
    bool bCampaignCompleted[CAMPAIGN_CUSTOM + 1];
    // Evidence: The chooser reads each completion flag through SoD 0x4ad0d0.
    // The bool return follows the serialized array. Name inferred.
    bool isCampaignCompleted(int campaign) const
    {
        return bCampaignCompleted[campaign];
    }

private:
    // Each pool has a hero vector and a separate list of artifacts
    // collected from heroes left behind.
    //
    // Evidence: Windows 0x45f560 and 0x45f7b0 destroy the nested vectors at
    // +0x3c and +0x4c. The first uses a 0x492 stride for hero.
    // Dreamcast kept fixed arrays, as in the older save format.
    std::vector<std::vector<hero> > carryover_pool;
    std::vector<std::vector<type_artifact> > carryover_artifact;

public:
    // Evidence: SoD reads the signed scenario byte at 0x4a29b0 and the campaign
    // ordinal at 0x4a3920. The latter getter's name is inferred.
    int get_scenario_id() const { return iCurMap; }
    void set_scenario(int map) { iCurMap = map; }
    int getCurrentCampaign() const { return iCurrentCampaign; }
    // Placement modifies the hero pool. The portrait query reads the
    // const pool, and transfer takes a copy of the artifacts.
    //
    // Evidence: SoD keeps distinct mutable and const hero accessors at 0x4f1920
    // and 0x4eeea0. The artifact lookup is at 0x4f1bd0.
    std::vector<hero>& get_hero_pool(int pool)
    {
        return carryover_pool[pool];
    }
    const std::vector<hero>& get_hero_pool(int pool) const
    {
        return carryover_pool[pool];
    }
    const std::vector<type_artifact>& get_artifact_pool(int pool) const
    {
        return carryover_artifact[pool];
    }
    // Dead in retail (never called; SoD 3.1, confirmed in Complete):
    // set_won creates the hero and artifact pools directly.
    //
    // Evidence: The header introduces the pool count and an empty hero vector
    // before template expansion in campaignwindow. SoD emits size at
    // 0x4adae0 and the destructor chain at 0x4aeb20. Complete retains
    // the destructors at 0x45fc50 and 0x45fc90. An artifact temporary
    // also advances the artifact destructor, contrary to SoD order.
    // No emitted body fixes the name, append or return value.
    int addCrossoverHeroPool()
    {
        carryover_pool.push_back(std::vector<hero>());
        return carryover_pool.size() - 1;
    }
    t_scenario_state& get_scenario(int map) { return m_mapScores[map]; }
    const t_scenario_state& get_scenario(int map) const { return m_mapScores[map]; }
    int get_bonus_choice() const { return briefing_choice; }
    void set_bonus_choice(int choice) { briefing_choice = choice; }
    int get_last_hero_pool_id() const;
    // Each cheat marks the entire campaign.
    //
    // Evidence: all four cheat handlers reach this setter at SoD 0x41d3f0.
    void set_cheated(bool cheater);
    // The high score table checks this flag.
    //
    // Evidence: SoD 0x584820.
    bool is_cheater() const { return bIsCheater; }

    std::vector<t_scenario_state> m_mapScores;

public:
    // Heroes already assigned to placeholders on this map.
    //
    // Evidence: SoD uses the same vector::size as the map's hero IDs at 0x4a7980
    // and calls allocator<THeroID>::construct at 0x4a8960.
    std::vector<THeroID> assigned_carryover;

    // Evidence: SoD 0x4f0fc0 takes the address of the by-value argument.
    // Mac 0x9510c also copies the ID first.
    void use_hero(THeroID heroId)
    {
        assigned_carryover.push_back(heroId);
    }
    t_campaign_state();
    void selectCampaign(int campaignIndex, const char* filename);
    void show_prolog(t_campaign_header& header);
    // oldmain records the win before saving and shows the epilogue after.
    void set_won(const t_campaign_header& header);
protected:
    void trim_hero_pools(const t_campaign_header& header);
public:
    int get_pool_scenario(int slot) const;
    void show_epilog(t_campaign_header& header);
    void start_scenario(int option);
    void DoPreLoadCustomization() const;
    // Test whether every scenario is complete. Only set_won records
    // the campaign victory.
    //
    // Evidence: Dreamcast's CampaignComplete marked the campaign as complete.
    bool campaign_won() const;
    // Evidence: Dreamcast declares GetDifficulty between GetExpCap and get_score and
    // never calls it; no native image has a body.
    int GetDifficulty() const;
    int get_score() const;
    int get_total_time() const;
    // Evidence: convert_placeholders expands this lookup. SoD 0x4f1020 and Mac
    // 0x9514c retain it separately.
    hero* find_hero(THeroID heroId);
    void write(TAbstractFile* outfile);
    void read(TAbstractFile* infile, int saveVersion);

    // Evidence: SoD 0x4f1950 supports this nullary overload returning a reference.
    VA(0x0057C780, 0x0E)  // hd-crossbuild masked identity + sole retail caller
    t_scenario_state& get_scenario()
    {
        return m_mapScores[iCurMap];
    }
};
SIZE(t_campaign_state, 0x7c);

#endif  /* HOMM3_SAVEGAME_H */
