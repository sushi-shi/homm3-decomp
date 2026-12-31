// Save slots and campaign progress.
#ifndef HOMM3_SAVEGAME_H
#define HOMM3_SAVEGAME_H

#include <bitset>
#include <string>
#include <string.h>
#include <vector>

#include "fixed_ints.h"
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
//   version    16..18   19..24   25..30       31..39        40..43
//   product     RoE      gap       AB     Shadow of Death   in file
//
// Version 43 is version 42 with two changes. ERA writes it for every game with
// scripts, and for a map with more than 255 signs, mines, garrisons or boats:
//
//   header   length (4)   choice of the scripts   the rest
//                         and their options       with counts of 4 bytes
//                         (era_choice.h)          instead of 1
//
// The counts are those of signs, mines, garrisons and boats, and the number of
// a boat.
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
#define SAVE_FORMAT_WIDE_POOLS 43

// The number of human players determines the .GM1, .GM2, etc. suffix
// for ordinary saves.
extern i32 giNumHumanPlayers;

// Loading a save restores these player flags for the selection window.
extern i32 g_wasHuman[kNumPlayers];

// With HD+ a save holds nothing but the game: the bytes the game leaves
// unset (reserved bytes, the ends of name buffers, the ends of the
// players' system ids, the unused bits of map points, the unused part of a
// Seer's reward) are written as zeros, so two machines with the same game
// write the same file. What loads is the same either way.
bool DeterministicSaves();
// Zero, for such a save, the bits of a map point that hold no coordinate:
//
//     bit   31  29      25             15   9          0
//           | 0 | z(4)  | y(10)         | 0 | x(10)    |
void ClearUnusedBits(type_point& point);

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
struct t_scenario_state {
public:
    bool m_completed;
    i32 m_days;
    i32 m_score;
    i32 m_index;
    i32 m_completeOrder;

    t_scenario_state();
    void read(TAbstractFile* infile);
    void write(TAbstractFile* outfile);
};

// Built-in campaigns follow the file order in campaignMapNames, with
// seven from Restoration of Erathia, six from Armageddon's Blade and
// seven from Shadow of Death. Custom campaigns share one slot.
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
    u8 bSecretActive;
    i8 iCurMap;
    i32 iCurrentCampaign;
    i32 NumMapRegions;
    i8 m_crossoverArrayIndex;
    i32 briefing_choice;
    std::string CampaignFilename;
    std::string get_file_name() const { return CampaignFilename; }
    bool bCampaignCompleted[CAMPAIGN_CUSTOM + 1];
    bool isCampaignCompleted(i32 campaign) const
    {
        return bCampaignCompleted[campaign];
    }

private:
    // Each pool has a hero vector and a separate list of artifacts
    // collected from heroes left behind.
    std::vector<std::vector<hero> > carryover_pool;
    std::vector<std::vector<type_artifact> > carryover_artifact;

public:
    i32 get_scenario_id() const { return iCurMap; }
    void set_scenario(i32 map) { iCurMap = map; }
    i32 getCurrentCampaign() const { return iCurrentCampaign; }
    // Placement modifies the hero pool. The portrait query reads the
    // const pool, and transfer takes a copy of the artifacts.
    std::vector<hero>& get_hero_pool(i32 pool)
    {
        return carryover_pool[pool];
    }
    const std::vector<hero>& get_hero_pool(i32 pool) const
    {
        return carryover_pool[pool];
    }
    const std::vector<type_artifact>& get_artifact_pool(i32 pool) const
    {
        return carryover_artifact[pool];
    }
    // Never called.
    // set_won creates the hero and artifact pools directly.
    i32 addCrossoverHeroPool()
    {
        carryover_pool.push_back(std::vector<hero>());
        return carryover_pool.size() - 1;
    }
    t_scenario_state& get_scenario(i32 map) { return m_mapScores[map]; }
    const t_scenario_state& get_scenario(i32 map) const { return m_mapScores[map]; }
    i32 get_bonus_choice() const { return briefing_choice; }
    void set_bonus_choice(i32 choice) { briefing_choice = choice; }
    i32 get_last_hero_pool_id() const;
    // Each cheat marks the entire campaign.
    void set_cheated(bool cheater);
    // The high score table checks this flag.
    bool is_cheater() const { return bIsCheater; }

    std::vector<t_scenario_state> m_mapScores;

public:
    // Heroes already assigned to placeholders on this map.
    std::vector<THeroID> assigned_carryover;

    void use_hero(THeroID heroId)
    {
        assigned_carryover.push_back(heroId);
    }
    t_campaign_state();
    void selectCampaign(i32 campaignIndex, const char* filename);
    void show_prolog(t_campaign_header& header);
    // oldmain records the win before saving and shows the epilogue after.
    void set_won(const t_campaign_header& header);
protected:
    void trim_hero_pools(const t_campaign_header& header);
public:
    i32 get_pool_scenario(i32 slot) const;
    void show_epilog(t_campaign_header& header);
    void start_scenario(i32 option);
    void DoPreLoadCustomization() const;
    // Test whether every scenario is complete. Only set_won records
    // the campaign victory.
    bool campaign_won() const;
    i32 GetDifficulty() const;
    i32 get_score() const;
    i32 get_total_time() const;
    hero* find_hero(THeroID heroId);
    void write(TAbstractFile* outfile);
    bool read(TAbstractFile* infile, i32 saveVersion);

    t_scenario_state& get_scenario()
    {
        return m_mapScores[iCurMap];
    }
};

#endif
