// Campaign files, scenarios and starting bonuses.
#ifndef HOMM3_CUSTOMCAMPAIGN_H
#define HOMM3_CUSTOMCAMPAIGN_H

#include "fixed_ints.h"
#include "maptext.h"
#include "savegame.h"

// A scenario may specify a movie, narration track and subtitles for
// its prologue and another set for its epilogue.
struct t_campaign_movie {
    i32 m_video;
    i32 m_audio;
    MapText m_subtitles;

    // subtitles: m_subtitles in the player's language.
    void play(const char* subtitles);
    void read(TAbstractFile* infile, bool checkFile);
};

// A scenario can offer a choice of bonuses from these eight types.
class t_start_bonus {
public:
    virtual ~t_start_bonus();
    virtual bool bonus_is_bitmap() const = 0;
    virtual const char* get_bonus_image_name() const = 0;
    virtual i32 get_bonus_frame() const = 0;
    virtual std::string get_right_click_text() const = 0;
    virtual void give_bonus(i32 whichPlayer) = 0;
    virtual void read(TAbstractFile* file, bool checkFile) = 0;
    // Only the building bonus remaps its index for the player's town.
    virtual void update(TTownType town);
};

class t_start_spell_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual i32 get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(i32 whichPlayer);
    virtual void read(TAbstractFile* file, bool checkFile);

    i32 m_hero;
    i32 m_spell;
};

// A scroll uses the spell's file format and icon but goes in the
// hero's inventory.
class t_start_spell_scroll_bonus : public t_start_spell_bonus {
public:
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(i32 whichPlayer);
};

class t_start_creature_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual i32 get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(i32 whichPlayer);
    virtual void read(TAbstractFile* file, bool checkFile);

    i32 m_hero;
    TCreatureType m_creature;
    i32 m_count;
};

// The file supplies a building only. The player's main town determines
// the building index and bitmap when the map header is available.
class t_start_building_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual i32 get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(i32 whichPlayer);
    virtual void read(TAbstractFile* file, bool checkFile);
    virtual void update(TTownType town);

    TTownType m_town;
    i32 m_building;
};

class t_start_artifact_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual i32 get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(i32 whichPlayer);
    virtual void read(TAbstractFile* file, bool checkFile);

    i32 m_hero;
    i32 m_artifact;
};

// The four signed skill deltas are read directly into m_skills.
class t_start_primary_skill_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual i32 get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(i32 whichPlayer);
    virtual void read(TAbstractFile* file, bool checkFile);

    i32 m_hero;
    char m_skills[kNumPrimarySkills];
};

class t_start_secondary_skill_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual i32 get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(i32 whichPlayer);
    virtual void read(TAbstractFile* file, bool checkFile);

    i32 m_hero;
    i32 m_skill;
    i32 m_level;
};

// Two negative resource IDs select either wood and ore or all four rare
// resources. Each resource in the group receives the same amount.
class t_start_resource_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual i32 get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(i32 whichPlayer);
    virtual void read(TAbstractFile* file, bool checkFile);

    i32 m_resource;
    i32 m_amount;
};

// The scenario's options byte selects a list of bonuses, a crossover
// pool or a starting hero. Zero leaves the scenario without options.
class t_scenario_start_options {
public:
    // UpdateBonusIcons centres the frames when there are two choices.
    enum EChoiceCount {
        CHOICE_COUNT_PAIR = 2
    };
    virtual ~t_scenario_start_options();
    virtual bool bonus_is_bitmap(i32 which) const = 0;
    virtual i32 get_bonus_count() const = 0;
    virtual const char* get_bonus_image_name(const t_campaign_state& campaign, i32 which) const = 0;
    virtual i32 get_bonus_frame(i32 which) const = 0;
    // By default a scenario with any carryover uses the latest pool.
    virtual i32 get_hero_pool_id(const t_scenario& scenario, i32 which) const;
    // The crossover option also needs the source map's header.
    virtual std::string get_right_click_text(t_campaign_header& campaign, i32 which) const = 0;
    virtual THeroID get_start_hero(i32 which) const;
    virtual i32 get_start_position(i32 which) const = 0;
    virtual void read(TAbstractFile* file, bool checkFile) = 0;
    virtual void setup_map(t_scenario& scenario) = 0;
    virtual void update(NewSMapHeader& header) = 0;
    virtual bool uses_hero_pool(const t_scenario& scenario, i32 value) const;
};

// All the bonuses in a list belong to the same player.
class t_bonus_options : public t_scenario_start_options {
public:
    virtual ~t_bonus_options();
    virtual bool bonus_is_bitmap(i32 which) const;
    virtual i32 get_bonus_count() const;
    virtual const char* get_bonus_image_name(const t_campaign_state& campaign, i32 which) const;
    virtual i32 get_bonus_frame(i32 which) const;
    virtual std::string get_right_click_text(t_campaign_header& campaign, i32 which) const;
    virtual i32 get_start_position(i32 which) const;
    virtual void read(TAbstractFile* file, bool checkFile);
    virtual void setup_map(t_scenario& scenario);
    virtual void update(NewSMapHeader& header);

    i32 m_player;
    std::vector<t_start_bonus*> m_bonuses;
};

// Each crossover choice identifies a recipient and the scenario
// whose saved score points to the hero pool.
struct t_crossover_option {
    i8 m_player;
    i8 m_scenario;
};

class t_crossover_options : public t_scenario_start_options {
protected:
    const hero* get_first_carryover_hero(const t_campaign_state& campaign, i32 which) const;

public:
    virtual bool bonus_is_bitmap(i32 which) const;
    virtual i32 get_bonus_count() const;
    virtual const char* get_bonus_image_name(const t_campaign_state& campaign, i32 which) const;
    virtual i32 get_bonus_frame(i32 which) const;
    virtual i32 get_hero_pool_id(const t_scenario& scenario, i32 which) const;
    virtual std::string get_right_click_text(t_campaign_header& campaign, i32 which) const;
    virtual i32 get_start_position(i32 which) const;
    virtual void read(TAbstractFile* file, bool checkFile);
    virtual void setup_map(t_scenario& scenario);
    virtual void update(NewSMapHeader& header);
    virtual bool uses_hero_pool(const t_scenario& scenario, i32 value) const;

    std::vector<t_crossover_option> m_choices;
};

// Each choice stores a one-byte player number and a two-byte hero
// ID in the file. A hero ID of eHeroNone requests a random hero.
struct t_start_hero_option {
    i32 m_player;
    THeroID m_hero;
};

class t_start_hero_options : public t_scenario_start_options {
public:
    virtual bool bonus_is_bitmap(i32 which) const;
    virtual i32 get_bonus_count() const;
    virtual const char* get_bonus_image_name(const t_campaign_state& campaign, i32 which) const;
    virtual i32 get_bonus_frame(i32 which) const;
    virtual std::string get_right_click_text(t_campaign_header& campaign, i32 which) const;
    virtual THeroID get_start_hero(i32 which) const;
    virtual i32 get_start_position(i32 which) const;
    virtual void read(TAbstractFile* file, bool checkFile);
    virtual void setup_map(t_scenario& scenario);
    virtual void update(NewSMapHeader& header);

    std::vector<t_start_hero_option> m_choices;
};

// Each scenario describes one region. Some regions have no map data.
class t_scenario {
public:
    std::string m_name;
    i32 m_offset;

private:
    // The compressed map size gives the offset to the next map.
    i32 m_mapDataSize;

public:
    std::vector<bool> m_prerequisites;

    MapText m_regionDesc;

    i8 m_regionColor;
    char m_difficulty;
    t_campaign_movie* m_prologue;
    t_campaign_movie* m_epilogue;
    bool m_retainXp;
    bool m_retainPskills;
    bool m_retainSskills;
    bool m_retainSpellbook;
    bool m_retainArtifacts;

private:
    // The map header gives each player a quota for unnamed heroes.
    i32 m_crossoverHeroCounts[kNumPlayers];

public:
    // Named heroes reserved by this map.
    std::vector<THeroID> m_heroPlaceholders;
    std::bitset<kNumCreatureTypes> m_crossoverCreatures;
    std::bitset<kNumArtifacts> m_crossoverArtifacts;

    // Owned by this scenario.
    t_scenario_start_options* m_options;

    i32 get_bonus_count() const { return m_options->get_bonus_count(); }
    // The briefing asks the scenario for its icon, frame and file name.
    bool bonus_is_bitmap(i32 which) const;
    i32 get_bonus_frame(i32 which) const;
    const char* get_bonus_image_name(const t_campaign_state& campaign, i32 which) const;
    i32 get_starting_position(i32 choice) const;

    t_scenario();
    // The number of regions determines the prerequisite mask width.
    void read(TAbstractFile* infile, i32 numScenarios,
              i32 campaignVersion, bool checkFile);
    void copyCrossoverArmy(const armyGroup& source, armyGroup& destination) const;
    void copyCrossoverArtifacts(const hero& source, hero& destination) const;
    // Place a carried hero or generate one for an unfilled placeholder.
    bool initializeCrossoverHero(t_hero_placeholder* placeholder,
                                 hero* sourceHero);
    bool placeStartingHero(t_hero_placeholder* placeholder);
    // Named placeholders take precedence over power-ranked ones.
    bool convert_placeholders();
    // Pass eligible artifacts on before applying the chosen bonus.
    void setup_map();
    bool start(std::streambuf& stream, i32 option);
    // map: this scenario, for its texts.
    void show_movie(bool epilogue, const TMapOfText& map);
    bool available() const;
    std::string get_right_click_text(t_campaign_header& campaign, i32 option) const;
    ~t_scenario();
    bool get_map_header(std::streambuf& stream, NewSMapHeader& mapHeader,
                        i32 which);
    void get_reserved_heroes(bool* wanted) const;
    bool has_carryover(i32 player) const;
    i32 get_size() const { return m_mapDataSize; }
    i8 get_color() const { return m_regionColor; }
    char get_difficulty() const { return m_difficulty; }
    // Without a bonus number, return the region description. map: this scenario.
    std::string get_right_click_text(const TMapOfText& map) const
    {
        return m_regionDesc.shown(MAP_TEXT_REGION, map);
    }
    void set_start(i32 offset) { m_offset = offset; }
    bool valid() const { return m_mapDataSize > 0; }
    i32 getMaxCrossoverHeroes() const;
    void update(NewSMapHeader& mapHeader);
    bool uses_pool(i32 pool) const;
};

class t_campaign_header {
public:
    enum EFileError {
        CAMPAIGN_FILE_OK = 0,
        CAMPAIGN_FILE_OPEN_FAILED = 1,
        CAMPAIGN_FILE_VERSION_UNSUPPORTED = 2,
        CAMPAIGN_FILE_STATE_MISMATCH = 3,
        CAMPAIGN_FILE_DAMAGED = 4
    };

    EFileError m_fileError;

    std::string m_fileName;

    i32 m_campaignVersion;
    i32 m_regionMap;

    MapText m_campaignName;
    MapText m_campaignDesc;
    std::vector<t_scenario*> m_scenarios;

    // open creates a filebuf for loose maps or a stringbuf with the bytes
    // of an archive entry.
    std::streambuf* m_stream;
    bool m_variableDifficulty;
    i32 m_campaignMusic;

    static void list_files(std::vector<std::string>& names);
    t_campaign_header(const char* filename);
    ~t_campaign_header();
    bool can_change_difficulty() const { return m_variableDifficulty; }
    bool open();
    bool openForProgress(const t_campaign_state& state, bool useSavedChoice = false);
    void showError() const;
    bool get_map_header(i32 which, NewSMapHeader& mapHeader);
    i32 get_error() const { return m_fileError; }
    i32 getRegionMap() const { return m_regionMap; }
    // For its texts: scenarios count from 0, and -1 is the campaign itself.
    TMapOfText get_map(i32 scenario = -1) const
    {
        return TMapOfText("maps", m_fileName, scenario + 1);
    }
    std::string get_name() const
    {
        return m_campaignName.shown(MAP_TEXT_CAMPAIGN_NAME, get_map());
    }
    std::string get_description() const
    {
        return m_campaignDesc.shown(MAP_TEXT_CAMPAIGN_DESCRIPTION, get_map());
    }
    std::string get_file_name() const;
    void startMusic();
    void compute_scenario_flags(bool* available);
    bool start_scenario(i32 which, i32 option);
    void show_movie(i32 which, bool epilogue);
    void close();
    i32 get_valid_scenario_count() const;
    void get_reserved_heroes(bool* wanted) const;
    i32 get_region_count() const { return m_scenarios.size(); }
    t_scenario* get_scenario(i32 which) { return m_scenarios[which]; }
    const t_scenario* get_scenario(i32 which) const { return m_scenarios[which]; }
    // The briefing asks for the player assigned to the chosen option.
    i32 get_starting_position(i32 which, i32 choice) const
    {
        return m_scenarios[which]->get_starting_position(choice);
    }

    void clear();

private:
    bool readHeader(bool checkFile);
};

// Campaign logic and cheat handlers include this header. The lobby
// only needs the state declared in savegame.h.
inline i32 t_campaign_state::get_last_hero_pool_id() const
{
    return m_crossoverArrayIndex;
}

inline void t_campaign_state::set_cheated(bool cheater)
{
    bIsCheater = cheater;
}

inline bool t_scenario::has_carryover(i32 player) const
{
    return m_crossoverArtifacts.count() > 0
        || m_heroPlaceholders.size() > 0
        || m_crossoverHeroCounts[player] > 0;
}

// The briefing asks the option record which image to show.
inline bool t_scenario::bonus_is_bitmap(i32 which) const
{
    return m_options->bonus_is_bitmap(which);
}

inline i32 t_scenario::get_bonus_frame(i32 which) const
{
    return m_options->get_bonus_frame(which);
}

inline const char* t_scenario::get_bonus_image_name(
    const t_campaign_state& campaign, i32 which) const
{
    return m_options->get_bonus_image_name(campaign, which);
}

inline i32 t_scenario::get_starting_position(i32 choice) const
{
    return m_options->get_start_position(choice);
}

#endif
