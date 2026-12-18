// savegame.h - save slots and the campaign progress shared by game and its save header.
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

// Retail .bss 0x699274. game::SaveGame formats it into "%s.GM%d" for an
// ordinary (non-campaign, non-tutorial) save, which is what makes the
// familiar .GM1 / .GM2 extensions - so it is a save-slot or player-count
// selector. Dreamcast's giNumHumanPlayers; kb.cpp owns the definition.
extern int giNumHumanPlayers;

// Retail 0x69fda4: saved human-player flags shared by game::Load and the
// selection window's saved-game and lobby slot restoration.
extern int g_wasHuman[kNumPlayers];

class CMapHeaderData;
class NewSMapHeader;
struct t_hero_placeholder;
class TAbstractFile;
class t_scenario;
class t_campaign_header;

// The two 0x10-byte sub-objects t_campaign_state carries at +0x3c and +0x4c.
// TCampaignWindow's constructor is the proof: `gpGame->campaign =
// t_campaign_state()` is a compiler-generated memberwise assignment there, and it
// calls a distinct out-of-line operator= for each slot (0x45f5e0, 0x45f810)
// with the mirror destructors in the temporary's teardown (0x45f560,
// 0x45f7b0). Both destructors walk an outer array of 0x10-byte vectors and
// free each one, i.e. both members are std::vector<std::vector<T> >:
// 0x45f560's leaves are destroyed one at a time with a 0x492 stride - the
// byte-for-byte size of `hero`, which with the Dreamcast's
// t_campaign_state::clear_carryover_pool(TCarryOverPoolNumber) identifies the
// +0x3c slot as the campaign's carry-over hero pools - while 0x45f7b0's
// inner elements are the artifacts read by t_campaign_state::read.

// Complete's per-scenario campaign progress record. The name and return type
// survive in the independently located HD GetCurrentScenario signature;
// retail fixes the 0x14 stride and the completed/days/score head. The two
// four-byte tail fields complete the same cross-build record instead of
// leaving source-visible state as anonymous padding.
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

// The DC campaign backend stored map_traits[8][32] at SCampaign+1408,
// each 36-byte TCustomCampaignTraits owning two 8-byte TArtifactRequirement
// records. Its init/set/constructor helpers and InitCampaignMapTraits populated
// that fixed table (dc 0x7cc8c/0x7cccc/0x7cd4c, 0xbcd20..0xbcd90).
// Complete's 0x7c-byte t_campaign_state instead owns dynamic hero/artifact pools and
// t_scenario_state progress records; t_scenario::read (0x487e40) loads
// per-scenario retention flags and crossover artifact masks from the campaign
// file. The fixed-table helpers have no storage-compatible desktop owner.
// DC GetExpCap (CustomCampaign.h:225, dc 0xd5944) indexed that table; retail
// hero::GiveExperience (0x4e33b0) reads NewSMapHeader::m_maxHeroLevel and converts
// the level through getExperience. DC game::mark_campaign_map_won (0xbc384)
// wrote three fixed progress arrays. Complete's t_campaign_state::set_won
// (0x489820) owns the dynamic scenario record, completion order and crossover
// pools, and is called directly by oldmain. These retired interfaces are
// recorded individually in config/source/dc_only.tsv.

// The campaign ordinal, t_campaign_state::iCurrentCampaign. TCampaignWindow
// selects a built-in campaign by its index into campaignwindow.cpp's
// campaignMapNames (retail .data 0x66cadc), and the members are named
// after those files: Restoration of Erathia's seven (0..6), Armageddon's
// Blade's six (7..12) and Shadow of Death's seven (13..19), the split
// TCampaignWindow's pages and the save list's version icons follow.
// t_custom_campaign_window::start_campaign() selects a campaign file of the
// player's as CAMPAIGN_CUSTOM (saves before version 36 stored it as 13,
// which t_campaign_state::read moves), and the constructor's CAMPAIGN_NONE is no
// campaign. Invented names: no source spelling of this enum survives.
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
    // Dreamcast types it char; Complete's DoCampaignWindow is exact only with
    // signed char (99.89% as char).
    signed char iCurMap;
    // The alignment gaps after currentMap, crossoverArrayIndex and
    // campaignCompleted are deliberately IMPLICIT. Retail's generated
    // assignment does not copy them; naming them as char members created two
    // extra byte-copy loops in TCampaignWindow's constructor.
    int iCurrentCampaign;
    int NumMapRegions;
    signed char m_crossoverArrayIndex;
    int briefing_choice;
    // +0x14, and a std::string rather than the char[0x10] this was: the
    // memberwise assignment in TCampaignWindow's constructor drives the
    // slot through basic_string::assign(that, 0, npos) (0x404860, with the
    // npos word at 0x63a60c) and the temporary's teardown ends on
    // basic_string::_Tidy(true) against it. Same 0x10 width, so nothing
    // after it moves.
    std::string CampaignFilename;
    // A header inline: the /Od SoD 3.1 build emits it as a COMDAT in the
    // run of header getters after TCampaignBrief's constructor (0x4a5df0),
    // and retail's out-of-line copy sits among campaignbrief.obj's COMDATs.
    // Its jump (bucket 4289 of 4289..4289) fits get_file_name.
    VA(0x0045a3e0, 0x134)
    MAC_ADDRESS(0x06774c, 0x24)
    std::string get_file_name() const { return CampaignFilename; }
    bool bCampaignCompleted[21];
    // SoD 0x4ac78b and thirteen other calls in the campaign chooser
    // read this flag through 0x4ad0d0. Its caller tests AL in the same
    // way as campaign_won. The save reader fills a bool array at
    // 0x4f59d0. The return type follows the array. Name inferred.
    bool isCampaignCompleted(int campaign) const
    {
        return bCampaignCompleted[campaign];
    }

private:
    // +0x3c / +0x4c: the carry-over hero pools and the artifact pools
    // (proved by the two out-of-line operator=/destructor pairs above).
    std::vector<std::vector<hero> > carryover_pool;
    std::vector<std::vector<type_artifact> > carryover_artifact;

public:
    // The /Od SoD 3.1 game reads the two through these (0x4a29b0,
    // `movsx eax, byte ptr [ecx + 2]`, from 13 functions; 0x4a3920,
    // `mov eax, [ecx + 4]`, from 25); names inferred.
    int get_scenario_id() const { return iCurMap; }
    // The /Od SoD 3.1 campaign brief sets the map through this (0x4a74f0,
    // `mov [ecx + 2], byte arg` from an int argument); name inferred.
    void set_scenario(int map) { iCurMap = map; }
    int getCurrentCampaign() const { return iCurrentCampaign; }
    // Scenario code can change carried heroes. It takes a copy of
    // the artifacts from a read-only pool. SoD 3.1 calls 0x4f1920
    // from placement and transfer, and 0x4f1bd0 only from transfer.
    // The icon lookup uses the const pool and score at 0x4eeea0 and
    // 0x4eeed0. VC6 emits those two in definition order. Names inferred.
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
    // appends an empty carry-over hero pool and returns its index.
    // set_won appends the hero and artifact pools itself.
    //
    // Evidence: only the template emission order of the units that read
    // this header shows it. Its pool count and its temporary hero vector
    // put vector<vector<hero> >::size and vector<hero>'s destructor into
    // the first round of template instances: SoD 3.1 /Od emits the size
    // right behind the pool assignment (0x4adae0) and the destructor chain
    // behind the deleting destructor (0x4aeb20..0x4aec60), and Complete
    // keeps campaignwindow's ~vector<hero> and ~hero at 0x45fc50/0x45fc90
    // and customcampaign's size, capacity and _Ufill at 0x48b470, 0x48ce20
    // and 0x48d970. A temporary artifact vector as well moves
    // ~vector<type_artifact> ahead in SoD (campaignwindow successors
    // 120 -> 109), so the helper fills the hero pools only. Name and
    // statements inferred (docs/reference/link-layout.md).
    int addCrossoverHeroPool()
    {
        carryover_pool.push_back(std::vector<hero>());
        return carryover_pool.size() - 1;
    }
    // SoD 3.1 0x4a5e40 reads the mutable score.
    t_scenario_state& get_scenario(int map) { return m_mapScores[map]; }
    const t_scenario_state& get_scenario(int map) const { return m_mapScores[map]; }
    // The /Od SoD 3.1 game also reads and sets the briefing choice
    // (0x4a2b70 from oldmain, the campaign brief window and
    // t_bonus_options::setup_map, 0x4a5e70 from the brief's constructor)
    // through accessors. Names inferred.
    int get_bonus_choice() const { return briefing_choice; }
    void set_bonus_choice(int choice) { briefing_choice = choice; }
    int get_last_hero_pool_id() const;
    // Every cheat sets the campaign's flag through this (/Od 0x41d3f0,
    // `mov [ecx], byte arg`, from CheckAdvCheatCode, CheckCombatCheatCode,
    // kill_side and twelve menu cheats).
    //
    // Evidence: the SoD jump fits this spelling.
    void set_cheated(bool cheater);
    // The high score table asks the campaign for the flag through this
    // (/Od 0x584820, `mov al, [ecx]`, from
    // highScoreManager::AddScoreToHighScore).
    //
    // Evidence: is_cheater returning bool fits the SoD 3.1 jump table.
    bool is_cheater() const { return bIsCheater; }

    std::vector<t_scenario_state> m_mapScores;

public:
    // The hero IDs already assigned to placeholders in the current map.
    // SoD 3.1's resize (0x4f7600) calls the same vector::size as the map
    // header's hero IDs (0x4a7980). Its four-byte _Ufill (0x4fb9b0)
    // calls allocator<THeroID>::construct at 0x4a8960.
    std::vector<THeroID> assigned_carryover;

    // SoD 3.1 passes the ID by value (0x4f0bee). The receiver is t_campaign_state,
    // and 0x4f0fc0 passes the address of that parameter to the vector at
    // +0x6c. Mac 0x9510c also copies the ID before its call. Name inferred.
    void use_hero(THeroID heroId)
    {
        assigned_carryover.push_back(heroId);
    }
    t_campaign_state();
    void selectCampaign(int campaignIndex, const char* filename);
    // With a mutable header reference, show_prolog and show_epilog fit
    // both SoD jump intervals at 0x4f5900 and 0x4f5930.
    void show_prolog(t_campaign_header& header);
    // oldmain records the win before saving and shows the epilogue after.
    // set_won, trim_hero_pools and get_pool_scenario also fit the SoD 3.1
    // jump table. The Dreamcast customcampaign.obj roster stops before them.
    void set_won(const t_campaign_header& header);
protected:
    // Completion and pruning only query the supplied campaign header.
    void trim_hero_pools(const t_campaign_header& header);
public:
    int get_pool_scenario(int slot) const;
    void show_epilog(t_campaign_header& header);
    void start_scenario(int option);
    void DoPreLoadCustomization() const;
    // Dreamcast's SCampaign::CampaignComplete also marks the campaign
    // complete. The Windows vector scan only reads the scenario scores.
    // SoD 0x4f4ce8 uses the const subscript. The Windows name is inferred.
    bool campaign_won() const;
    // Dreamcast declares GetDifficulty between GetExpCap and get_score and
    // never calls it; no native image has a body.
    int GetDifficulty() const;
    int get_score() const;
    int get_total_time() const;
    // Provisional name; convert_placeholders retains this lookup's nested
    // vector::size calls while expanding the ordinary member itself.
    hero* find_hero(THeroID heroId);
    void write(TAbstractFile* outfile);
    // Retail-only load surface at 0x48a310; t_save_game_header::load passes the
    // stream and save version and the callee reads both.
    void read(TAbstractFile* infile, int saveVersion);

    // Evidence: the nullary get_scenario returning the reference fits the
    // SoD 3.1 jump table.
    VA(0x0057C780, 0x0E)  // hd-crossbuild masked identity + sole retail caller
    t_scenario_state& get_scenario()
    {
        return m_mapScores[iCurMap];
    }
};
SIZE(t_campaign_state, 0x7c);

#endif  /* HOMM3_SAVEGAME_H */
