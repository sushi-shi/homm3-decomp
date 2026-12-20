// customcampaign.h - campaign files, starting bonuses and old save records.
#ifndef HOMM3_CUSTOMCAMPAIGN_H
#define HOMM3_CUSTOMCAMPAIGN_H

#include "savegame.h"

// A scenario may specify a movie, narration track and subtitles for
// its prologue and another set for its epilogue.
struct t_campaign_movie {
    int m_video;
    int m_audio;
    std::string m_subtitles;

    void play();
    void read(TAbstractFile* infile);
};

// A scenario can offer a choice of bonuses from these eight types.
class t_start_bonus {
public:
    virtual ~t_start_bonus();
    virtual bool bonus_is_bitmap() const = 0;
    virtual const char* get_bonus_image_name() const = 0;
    virtual int get_bonus_frame() const = 0;
    virtual std::string get_right_click_text() const = 0;
    virtual void give_bonus(int whichPlayer) = 0;
    virtual void read(TAbstractFile* file) = 0;
    // Only the building bonus remaps its index for the player's town.
    virtual void update(TTownType town);
};

class t_start_spell_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual int get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(int whichPlayer);
    virtual void read(TAbstractFile* file);

    int m_hero;
    int m_spell;
};

// A scroll uses the spell's file format and icon but goes in the
// hero's inventory.
class t_start_spell_scroll_bonus : public t_start_spell_bonus {
public:
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(int whichPlayer);
};

class t_start_creature_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual int get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(int whichPlayer);
    virtual void read(TAbstractFile* file);

    int m_hero;
    int m_creature;
    int m_count;
};

// The file supplies a building only. The player's main town determines
// the building index and bitmap when the map header is available.
class t_start_building_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual int get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(int whichPlayer);
    virtual void read(TAbstractFile* file);
    virtual void update(TTownType town);

    TTownType m_town;
    int m_building;
};

class t_start_artifact_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual int get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(int whichPlayer);
    virtual void read(TAbstractFile* file);

    int m_hero;
    int m_artifact;
};

// The four signed skill deltas are read directly into m_skills.
class t_start_primary_skill_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual int get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(int whichPlayer);
    virtual void read(TAbstractFile* file);

    int m_hero;
    char m_skills[kNumPrimarySkills];
};

class t_start_secondary_skill_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual int get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(int whichPlayer);
    virtual void read(TAbstractFile* file);

    int m_hero;
    int m_skill;
    int m_level;
};

// Two negative resource IDs select either wood and ore or all four rare
// resources. Each resource in the group receives the same amount.
class t_start_resource_bonus : public t_start_bonus {
public:
    virtual bool bonus_is_bitmap() const;
    virtual const char* get_bonus_image_name() const;
    virtual int get_bonus_frame() const;
    virtual std::string get_right_click_text() const;
    virtual void give_bonus(int whichPlayer);
    virtual void read(TAbstractFile* file);

    int m_resource;
    int m_amount;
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
    virtual bool bonus_is_bitmap(int which) const = 0;
    virtual int get_bonus_count() const = 0;
    virtual const char* get_bonus_image_name(const t_campaign_state& campaign, int which) const = 0;
    virtual int get_bonus_frame(int which) const = 0;
    // By default a scenario with any carryover uses the latest pool.
    virtual int get_hero_pool_id(const t_scenario& scenario, int which) const;
    // The crossover option also needs the source map's header.
    virtual std::string get_right_click_text(t_campaign_header& campaign, int which) const = 0;
    virtual THeroID get_start_hero(int which) const;
    virtual int get_start_position(int which) const = 0;
    virtual void read(TAbstractFile* file) = 0;
    virtual void setup_map(t_scenario& scenario) = 0;
    virtual void update(NewSMapHeader& header) = 0;
    virtual bool uses_hero_pool(const t_scenario& scenario, int value) const;
};

// All the bonuses in a list belong to the same player.
class t_bonus_options : public t_scenario_start_options {
public:
    virtual ~t_bonus_options();
    virtual bool bonus_is_bitmap(int which) const;
    virtual int get_bonus_count() const;
    virtual const char* get_bonus_image_name(const t_campaign_state& campaign, int which) const;
    virtual int get_bonus_frame(int which) const;
    virtual std::string get_right_click_text(t_campaign_header& campaign, int which) const;
    virtual int get_start_position(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void setup_map(t_scenario& scenario);
    virtual void update(NewSMapHeader& header);

    int m_player;
    std::vector<t_start_bonus*> m_bonuses;
};

// Each crossover choice identifies a recipient and the scenario
// whose saved score points to the hero pool.
struct t_crossover_option {
    signed char m_player;
    signed char m_scenario;
};

class t_crossover_options : public t_scenario_start_options {
protected:
    const hero* get_first_carryover_hero(const t_campaign_state& campaign, int which) const;

public:
    virtual bool bonus_is_bitmap(int which) const;
    virtual int get_bonus_count() const;
    virtual const char* get_bonus_image_name(const t_campaign_state& campaign, int which) const;
    virtual int get_bonus_frame(int which) const;
    virtual int get_hero_pool_id(const t_scenario& scenario, int which) const;
    virtual std::string get_right_click_text(t_campaign_header& campaign, int which) const;
    virtual int get_start_position(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void setup_map(t_scenario& scenario);
    virtual void update(NewSMapHeader& header);
    virtual bool uses_hero_pool(const t_scenario& scenario, int value) const;

    std::vector<t_crossover_option> m_choices;
};

// Each choice stores a one-byte player number and a two-byte hero
// ID in the file. A hero ID of eHeroNone requests a random hero.
struct t_start_hero_option {
    int m_player;
    THeroID m_hero;
};

class t_start_hero_options : public t_scenario_start_options {
public:
    virtual bool bonus_is_bitmap(int which) const;
    virtual int get_bonus_count() const;
    virtual const char* get_bonus_image_name(const t_campaign_state& campaign, int which) const;
    virtual int get_bonus_frame(int which) const;
    virtual std::string get_right_click_text(t_campaign_header& campaign, int which) const;
    virtual THeroID get_start_hero(int which) const;
    virtual int get_start_position(int which) const;
    virtual void read(TAbstractFile* file);
    virtual void setup_map(t_scenario& scenario);
    virtual void update(NewSMapHeader& header);

    std::vector<t_start_hero_option> m_choices;
};

// Each scenario describes one region. Some regions have no map data.
class t_scenario {
public:
    std::string m_name;
    int m_offset;

private:
    // The compressed map size gives the offset to the next map.
    int m_mapDataSize;

public:
    std::vector<bool> m_prerequisites;

    std::string m_regionDesc;

    signed char m_regionColor;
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
    int m_crossoverHeroCounts[kNumPlayers];

public:
    // Named heroes reserved by this map.
    std::vector<THeroID> m_heroPlaceholders;
    std::bitset<kNumCreatureTypes> m_crossoverCreatures;
    std::bitset<kNumArtifacts> m_crossoverArtifacts;

    // Owned by this scenario.
    t_scenario_start_options* m_options;

    int get_bonus_count() const { return m_options->get_bonus_count(); }
    // The briefing asks the scenario for its icon, frame and file name.
    bool bonus_is_bitmap(int which) const;
    int get_bonus_frame(int which) const;
    const char* get_bonus_image_name(const t_campaign_state& campaign, int which) const;
    int get_starting_position(int choice) const;

    t_scenario();
    // The number of regions determines the prerequisite mask width.
    void read(TAbstractFile* infile, int numScenarios,
              int campaignVersion);
    void copyCrossoverArmy(const armyGroup& source, armyGroup& destination) const;
    // Place a carried hero or generate one for an unfilled placeholder.
    void initializeCrossoverHero(t_hero_placeholder* placeholder,
                                 hero* sourceHero);
    void placeStartingHero(t_hero_placeholder* placeholder);
    // Named placeholders take precedence over power-ranked ones.
    void convert_placeholders();
    // Pass eligible artifacts on before applying the chosen bonus.
    void setup_map();
    void start(std::streambuf& stream, int option);
    void show_movie(bool epilogue);
    bool available() const;
    std::string get_right_click_text(t_campaign_header& campaign, int option) const;
    ~t_scenario();
    void get_map_header(std::streambuf& stream, NewSMapHeader& mapHeader,
                        int which);
    void get_reserved_heroes(bool* wanted) const;
    bool has_carryover(int player) const;
    int get_size() const { return m_mapDataSize; }
    signed char get_color() const { return m_regionColor; }
    char get_difficulty() const { return m_difficulty; }
    // Without a bonus number, return the region description.
    std::string get_right_click_text() const { return m_regionDesc; }
    void set_start(int offset) { m_offset = offset; }
    bool valid() const { return m_mapDataSize > 0; }
    int getMaxCrossoverHeroes() const;
    void update(NewSMapHeader& mapHeader);
    bool uses_pool(int pool) const;
};

class t_campaign_header {
public:
    enum EFileError {
        CAMPAIGN_FILE_OK = 0,
        CAMPAIGN_FILE_OPEN_FAILED = 1,
        CAMPAIGN_FILE_VERSION_UNSUPPORTED = 2
    };

    EFileError m_fileError;

    std::string m_fileName;

    int m_campaignVersion;
    int m_regionMap;

    std::string m_campaignName;
    std::string m_campaignDesc;
    std::vector<t_scenario*> m_scenarios;

    char* m_data;
    // open creates a filebuf for loose maps or a strstreambuf over
    // m_data for an archive entry. close deletes the stream first.
    std::streambuf* m_stream;
    bool m_variableDifficulty;
    int m_campaignMusic;

    t_campaign_header(const char* filename);
    ~t_campaign_header();
    bool can_change_difficulty() const { return m_variableDifficulty; }
    bool open();
    bool get_map_header(int which, NewSMapHeader& mapHeader);
    int get_error() const { return m_fileError; }
    int getRegionMap() const { return m_regionMap; }
    std::string get_name() const { return m_campaignName; }
    std::string get_description() const { return m_campaignDesc; }
    std::string get_file_name() const;
    void startMusic();
    void compute_scenario_flags(bool* available);
    void start_scenario(int which, int option);
    void show_movie(int which, bool epilogue);
    void close();
    int get_valid_scenario_count() const;
    void get_reserved_heroes(bool* wanted) const;
    int get_region_count() const { return m_scenarios.size(); }
    t_scenario* get_scenario(int which) { return m_scenarios[which]; }
    const t_scenario* get_scenario(int which) const { return m_scenarios[which]; }
    // The briefing asks for the player assigned to the chosen option.
    int get_starting_position(int which, int choice) const
    {
        return m_scenarios[which]->get_starting_position(choice);
    }

    void clear();
};

// Campaign logic and cheat handlers include this header. The lobby
// only needs the state declared in savegame.h.
inline int t_campaign_state::get_last_hero_pool_id() const
{
    return m_crossoverArrayIndex;
}

inline void t_campaign_state::set_cheated(bool cheater)
{
    bIsCheater = cheater;
}

inline bool t_scenario::has_carryover(int player) const
{
    return m_crossoverArtifacts.count() > 0
        || m_heroPlaceholders.size() > 0
        || m_crossoverHeroCounts[player] > 0;
}

// The briefing asks the option record which image to show.
inline bool t_scenario::bonus_is_bitmap(int which) const
{
    return m_options->bonus_is_bitmap(which);
}

inline int t_scenario::get_bonus_frame(int which) const
{
    return m_options->get_bonus_frame(which);
}

inline const char* t_scenario::get_bonus_image_name(
    const t_campaign_state& campaign, int which) const
{
    return m_options->get_bonus_image_name(campaign, which);
}

inline int t_scenario::get_starting_position(int choice) const
{
    return m_options->get_start_position(choice);
}

// The old save format predates version 28. Only the campaign reader
// constructs these records.
namespace {
// The legacy stride is 0x462 bytes. The current hero spans 0x492 bytes
// and only shares some of the saved fields.
#pragma pack(push, 1)
struct t_old_hero : public type_obscuring_object {
    short mana;
    THeroID id;
    signed char playerOwner;
    char name[kMaxHeroNameLength + 1];
    THeroClass hero_class;
    unsigned char portrait;
    int targetX;
    int targetY;
    short targetZ;
    short last_magic_school_level;
    unsigned short target_distance;
    unsigned char target_is_critical;
    unsigned char patrolX;
    unsigned char patrolY;
    signed char patrolRadius;
    unsigned char facing;
    unsigned char formation;
    int maxMobility;
    int currMobility;
    int experience;
    short Level;
    unsigned long TrainingGroundFlags;
    unsigned long DefenseTowerFlags;
    unsigned long GardenOfRevelationFlags;
    unsigned long MercCampFlags;
    unsigned long PowerSchoolFlags;
    unsigned long TreeOfKnowledgeFlags;
    unsigned long LibraryFlags;
    unsigned long ArenaFlags;
    unsigned long MagicSchoolFlags;
    unsigned long WarSchoolFlags;
    unsigned long UniversityFlags;
    unsigned long Shrine1Flags;
    unsigned long Shrine2Flags;
    unsigned long Shrine3Flags;
    unsigned char iLevelSeed;
    unsigned char lastWisdom;
    armyGroup heroArmy;
    signed char SSLevel[kNumSecSkills];
    unsigned char SSOrder[kNumSecSkills];
    int numSSs;
    unsigned long flags;
    float turnExperienceToRVRatio;
    signed char dWalkSpellsCast;
    TSkillMastery disguiseLevel;
    TSkillMastery flightLevel;
    TSkillMastery waterWalkLevel;
    TSkillMastery identifyLevel;
    signed char moraleBonus;
    signed char luckBonus;
    unsigned char IsSleeping;
    long bounty;
    std::bitset<MAX_TOWNS_ON_MAP> TownSpecialGrantedMask;
    type_artifact equipped[kNumRoEArtifactSlots];
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    signed char backpack_count;
    unsigned char in_spellbook[kNumSpells];
    unsigned char available_spells[kNumSpells];
    signed char stats[kNumPrimarySkills];
    float aggression;
    long value_of_power;
    long value_of_duration;
    long value_of_knowledge;
    long value_of_spring;
    long value_of_well;
};

static void convertLegacyCampaignHero(hero& newHero,
                                      const t_old_hero& oldHero)
{
    newHero.id = oldHero.id;
    newHero.playerOwner = oldHero.playerOwner;
    strcpy(newHero.name, oldHero.name);
    newHero.hero_class = oldHero.hero_class;
    newHero.portrait = oldHero.portrait;
    newHero.last_magic_school_level = oldHero.last_magic_school_level;
    newHero.experience = oldHero.experience;
    newHero.Level = oldHero.Level;
    newHero.iLevelSeed = oldHero.iLevelSeed;
    newHero.lastWisdom = oldHero.lastWisdom;
    newHero.heroArmy = oldHero.heroArmy;
    memcpy(newHero.SSLevel, oldHero.SSLevel, sizeof(newHero.SSLevel));
    memcpy(newHero.SSOrder, oldHero.SSOrder, sizeof(newHero.SSOrder));
    newHero.numSSs = oldHero.numSSs;

    // Retail bug: the last iteration reads the first backpack item as
    // equipment for the fifth misc slot. Old heroes had only 18 slots.
    for (int equippedSlot = 0; equippedSlot < kNumArtifactSlots; ++equippedSlot) {
        type_artifact artifact = oldHero.equipped[equippedSlot];
        if (artifact.type != eArtifactNone)
            newHero.equip_artifact(artifact, TArtifactSlot(equippedSlot));
    }
    int index;
    for (index = 0; index < HERO_BACKPACK_CAPACITY; ++index) {
        type_artifact artifact = oldHero.backpack[index];
        if (artifact.type != eArtifactNone)
            newHero.add_to_backpack(artifact, index);
    }
    for (index = 0; index < kNumSpells; ++index) {
        if (oldHero.in_spellbook[index])
            newHero.AddSpell(index);
    }
    for (index = 0; index < kNumPrimarySkills; ++index)
        newHero.SetPrimarySkill(index, oldHero.stats[index]);
}

enum TCarryOverPoolNumber {
    e_pool_1 = 0,
    e_pool_2 = 1,
    e_pool_choice = 2,
    e_pool_both = 3
};

// The reader copies all five bytes straight from an old save.
struct LegacyCampaignArtifactRequirement {
    TArtifact artifact;
    signed char guard_bit;
};

struct LegacyCampaignMapTraits {
    int exp_cap;
    signed char num_incoming_heroes;
    signed char num_outgoing_heroes;
    TCarryOverPoolNumber incoming_hero_pool;
    TCarryOverPoolNumber outgoing_hero_pool;
    LegacyCampaignArtifactRequirement artifact_req[2];
    signed char starting_position[2];
    signed char difficulty;
};

struct t_old_campaign {
    enum { CAMPAIGN_SLOTS = 8, MAP_SLOTS = 32, POOL_COUNT = 2 };

    t_old_campaign() {}

    signed char iCurMap;
    signed char iCurrentCampaign;
    bool bIsCheater;
    unsigned char bSecretActive;
    unsigned char bCustomCampaign;
    int NumMapRegions;
    char CampaignFilename[61];
    unsigned char bScenarioChoosable[CAMPAIGN_SLOTS];
    unsigned char bMapChoosable[MAP_SLOTS];
    bool bMapWon[CAMPAIGN_SLOTS][MAP_SLOTS];
    short iCurDays[CAMPAIGN_SLOTS][MAP_SLOTS];
    short score[CAMPAIGN_SLOTS][MAP_SLOTS];
    // The reader promotes only seven of these eight completion flags.
    bool bCampaignCompleted[CAMPAIGN_SLOTS];
    int briefing_choice;
    LegacyCampaignMapTraits map_traits[CAMPAIGN_SLOTS][MAP_SLOTS];
    LegacyCampaignArtifactRequirement carryover_artifact;
    t_old_hero carryover_pool[POOL_COUNT][kMaxHeroesPerPlayer];
    signed char carryover_pool_size[POOL_COUNT];
    signed char assigned_carryover[kMaxHeroesPerPlayer];
};
#pragma pack(pop)
} // namespace

#endif
