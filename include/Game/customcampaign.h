// customcampaign.h - campaign files, starting bonuses and old save records.
#ifndef HOMM3_CUSTOMCAMPAIGN_H
#define HOMM3_CUSTOMCAMPAIGN_H

#include "savegame.h"

// A scenario may specify a movie, narration track and subtitles for
// its prologue and another set for its epilogue.
//
// The four SoD jumps for construction, destruction, read and play fit
// t_campaign_movie as a global class (0x4f28f0, 0x4efb20, 0x4ef5e0, 0x4f3d50).
struct t_campaign_movie {
    int m_video;
    int m_audio;
    std::string m_subtitles;

    void play();
    void read(TAbstractFile* infile);
};
SIZE(t_campaign_movie, 0x18);

// A scenario can offer a choice of bonuses from these eight types.
//
// The reader at 0x485190 selects a vtable at 0x63d9c0..0x63daa0 by
// the TScenarioBonusType byte. The base at 0x63d938 has six pure slots
// between the deleting destructor and update. Mac RTTI supplies all
// nine class names. Dreamcast handles the older bonuses in
// SCampaign::give_custom_items.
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
//
// Mac RTTI supplies the class names. The three Windows vtables at
// 0x63d98c, 0x63dad8 and 0x63db0c share the 13-slot base at 0x63d958.
// SoD emits the three option vectors at 0x4f79f0..0x4f7d40 before the
// prerequisite mask and the scenario pointers.
class t_scenario_start_options {
public:
    // UpdateBonusIcons centres the frames when there are two choices.
    enum EChoiceCount {
        CHOICE_COUNT_PAIR = 2
    };
    // The out-of-line destructor restores the vptr at 0x484f40.
    // The scalar deleting destructor follows at 0x484f50.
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
SIZE(t_bonus_options, 0x18);

// Each crossover choice identifies a recipient and the scenario
// whose saved score points to the hero pool.
//
// SoD's 22 vector and allocator jumps fit the struct name.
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
SIZE(t_crossover_options, 0x14);

// Each choice stores a one-byte player number and a two-byte hero
// ID in the file. A hero ID of eHeroNone requests a random hero.
//
// The 25 SoD vector and allocator jumps fit the struct name.
// get_start_hero returns THeroID at 0x4ef570.
struct t_start_hero_option {
    int m_player;
    THeroID m_hero;
};

// Evidence: t_scenario::read calls the implicit constructor at 0x4883d0.
// Mac 0x96734..0x96760 expands both vptr stores and constructs the vector.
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
SIZE(t_start_hero_options, 0x14);

// Each scenario describes one region. Some regions have no map data.
//
// SoD puts the scenario getters (0x4a5ea0..0x4a5ee0) between the
// progress and header getters after the briefing constructor.
class t_scenario {
public:
    std::string m_name;
    int m_offset;

private:
    // The compressed map size gives the offset to the next map.
    //
    // Evidence: Mac 0x97310 adds the size to the stream offset
    // before opening the next inflater. Windows treats it as signed.
    int m_mapDataSize;

public:
    // Mac uses MSL's packed vector<bool> (0x9d354 insert, 0x99fb8 test).
    // VC6's default allocator gives byte elements at +0x1c, as read by
    // compute_scenario_flags at 0x488f00.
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
    // Named heroes reserved by this map. Mac 0x941e4 uses the same
    // enum-vector cleanup as CMapHeaderData.
    std::vector<THeroID> m_heroPlaceholders;
    std::bitset<kNumCreatureTypes> m_crossoverCreatures;
    std::bitset<kNumArtifacts> m_crossoverArtifacts;

    // Owned by this scenario. SoD 0x4a3dd0 reads the pointer directly.
    t_scenario_start_options* m_options;

    int get_bonus_count() const { return m_options->get_bonus_count(); }
    // The briefing asks the scenario for its icon, frame and file name.
    // SoD 0x4a3d00, 0x4a3d40 and 0x4a3d80 forward to the option.
    bool bonus_is_bitmap(int which) const;
    int get_bonus_frame(int which) const;
    const char* get_bonus_image_name(const t_campaign_state& campaign, int which) const;
    int get_starting_position(int choice) const;

    t_scenario();
    // The number of regions determines the prerequisite mask width.
    void read(TAbstractFile* infile, int numScenarios,
              int campaignVersion);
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
    // SoD 0x4f1fc0 uses the const subscript. The membership flags
    // are single bytes, inferred to be bool from their use.
    void get_reserved_heroes(bool* wanted) const;
    bool has_carryover(int player) const;
    int get_size() const { return m_mapDataSize; }
    // Evidence: SoD 0x4a5ec0 admits plain char and excludes signed char as the
    // difficulty result. The file reader supplies read_char for both.
    signed char get_color() const { return m_regionColor; }
    char get_difficulty() const { return m_difficulty; }
    // Without a bonus number, return the region description.
    //
    // Evidence: Windows folds this getter with the quest completion
    // text getter at +0x28. Mac 0x68228 and SoD 0x4a7520 keep both.
    VA(0x0045bad0, 0x134)
    MAC_ADDRESS(0x068228, 0x24)
    std::string get_right_click_text() const { return m_regionDesc; }
    void set_start(int offset) { m_offset = offset; }
    // SoD 0x4a5ee0 tests the span directly.
    bool valid() const { return m_mapDataSize > 0; }
    int getMaxCrossoverHeroes() const;
    void update(NewSMapHeader& mapHeader);
    bool uses_pool(int pool) const;
};
SIZE(t_scenario, 0xa8);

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
    // Evidence: SoD 0x4a5f10 loads the full error word. The region index follows
    // at 0x4a5f30. Its original getter name is unknown.
    int get_error() const { return m_fileError; }
    int getRegionMap() const { return m_regionMap; }
    // SoD 0x4a5f50 and 0x4a5fa0 emit both string copies in the header
    // getter group after the briefing constructor.
    VA(0x0045a520, 0x134)
    MAC_ADDRESS(0x067098, 0x24)
    std::string get_name() const { return m_campaignName; }
    VA(0x0045a660, 0x134)
    MAC_ADDRESS(0x067074, 0x24)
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
    // trim_hero_pools uses the const vector subscript at SoD 0x4f57f0.
    const t_scenario* get_scenario(int which) const { return m_scenarios[which]; }
    // The briefing asks for the player assigned to the chosen option.
    // SoD 0x4a2b90 calls the const vector subscript directly.
    int get_starting_position(int which, int choice) const
    {
        return m_scenarios[which]->get_starting_position(choice);
    }

    void clear();
};
SIZE(t_campaign_header, 0x5c);

// Campaign logic and cheat handlers include this header. The lobby
// only needs the state declared in savegame.h.
//
// SoD 0x4edf30 sign-extends the crossover index at +0xc.
inline int t_campaign_state::get_last_hero_pool_id() const
{
    return m_crossoverArrayIndex;
}

inline void t_campaign_state::set_cheated(bool cheater)
{
    bIsCheater = cheater;
}

// SoD 3.1 /Od 0x4edf50 tests the two collections before reading the
// player's placeholder quota. Mac expands these tests at 0x93168.
inline bool t_scenario::has_carryover(int player) const
{
    return m_crossoverArtifacts.count() > 0
        || m_heroPlaceholders.size() > 0
        || m_crossoverHeroCounts[player] > 0;
}

// The briefing asks the option record which image to show.
//
// Evidence: an extra getter for m_options changes register use in
// Select and UpdateAllyEnemyFlags.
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
// constructs these records. The SoD 3.1 constructor jumps at 0x4f6670
// and 0x4f66b0 fit t_old_campaign and t_old_hero in the anonymous
// namespace shared with TStreamBufFile in CustomCampaign.cpp.
namespace {

// The packed save uses the Dreamcast hero field order after the
// 0x18-byte base. The legacy stride is 0x462 bytes. The current hero
// spans 0x492 bytes and only shares some of the saved fields.
#pragma pack(push, 1)
struct t_old_hero : public type_obscuring_object {
    short mana;                                     // +0x018
    THeroID id;                                     // +0x01a
    signed char playerOwner;                        // +0x01e
    char name[kMaxHeroNameLength + 1];              // +0x01f
    THeroClass hero_class;                          // +0x02c
    unsigned char portrait;                         // +0x030
    int targetX;                                    // +0x031
    int targetY;                                    // +0x035
    short targetZ;                                  // +0x039
    short last_magic_school_level;                  // +0x03b
    unsigned short target_distance;                 // +0x03d
    unsigned char target_is_critical;               // +0x03f
    unsigned char patrolX;                          // +0x040
    unsigned char patrolY;                          // +0x041
    signed char patrolRadius;                       // +0x042
    unsigned char facing;                           // +0x043
    unsigned char formation;                        // +0x044
    int maxMobility;                                // +0x045
    int currMobility;                               // +0x049
    int experience;                                 // +0x04d
    short Level;                                    // +0x051
    unsigned long TrainingGroundFlags;              // +0x053
    unsigned long DefenseTowerFlags;                // +0x057
    unsigned long GardenOfRevelationFlags;          // +0x05b
    unsigned long MercCampFlags;                    // +0x05f
    unsigned long PowerSchoolFlags;                 // +0x063
    unsigned long TreeOfKnowledgeFlags;             // +0x067
    unsigned long LibraryFlags;                     // +0x06b
    unsigned long ArenaFlags;                       // +0x06f
    unsigned long MagicSchoolFlags;                 // +0x073
    unsigned long WarSchoolFlags;                   // +0x077
    unsigned long UniversityFlags;                  // +0x07b
    unsigned long Shrine1Flags;                     // +0x07f
    unsigned long Shrine2Flags;                     // +0x083
    unsigned long Shrine3Flags;                     // +0x087
    unsigned char iLevelSeed;                       // +0x08b
    unsigned char lastWisdom;                       // +0x08c
    armyGroup heroArmy;                             // +0x08d
    signed char SSLevel[kNumSecSkills];             // +0x0c5
    unsigned char SSOrder[kNumSecSkills];           // +0x0e1
    int numSSs;                                     // +0x0fd
    unsigned long flags;                            // +0x101
    float turnExperienceToRVRatio;                  // +0x105
    signed char dWalkSpellsCast;                    // +0x109
    TSkillMastery disguiseLevel;                    // +0x10a
    TSkillMastery flightLevel;                      // +0x10e
    TSkillMastery waterWalkLevel;                   // +0x112
    TSkillMastery identifyLevel;                    // +0x116
    signed char moraleBonus;                        // +0x11a
    signed char luckBonus;                          // +0x11b
    unsigned char IsSleeping;                       // +0x11c
    long bounty;                                    // +0x11d
    std::bitset<MAX_TOWNS_ON_MAP> TownSpecialGrantedMask;         // +0x121
    type_artifact equipped[kNumRoEArtifactSlots];   // +0x129
    type_artifact backpack[HERO_BACKPACK_CAPACITY]; // +0x1b9
    signed char backpack_count;                     // +0x3b9
    unsigned char in_spellbook[kNumSpells];         // +0x3ba
    unsigned char available_spells[kNumSpells];     // +0x400
    signed char stats[kNumPrimarySkills];           // +0x446
    float aggression;                               // +0x44a
    long value_of_power;                            // +0x44e
    long value_of_duration;                         // +0x452
    long value_of_knowledge;                        // +0x456
    long value_of_spring;                           // +0x45a
    long value_of_well;                             // +0x45e
};
SIZE(t_old_hero, 0x462);

// Mac retains this pre-v28 conversion at 0x98cb0. Complete expands it
// into t_campaign_state::read. Chinese SoD at 0x4f63e0 reuses one loop
// index for the backpack, spells and primary skills. Its body precedes
// the two record constructors at 0x4f6670 and 0x4f66b0.
MAC_ADDRESS(0x098cb0, 0x218)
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

// Dreamcast CodeView TCarryOverPoolNumber, spelling and values.
enum TCarryOverPoolNumber {
    e_pool_1 = 0,
    e_pool_2 = 1,
    e_pool_choice = 2,
    e_pool_both = 3
};

// The reader copies all five bytes straight from an old save.
//
// Evidence: packed version of the Dreamcast TArtifactRequirement.
struct LegacyCampaignArtifactRequirement {
    TArtifact artifact;
    signed char guard_bit;
};
SIZE(LegacyCampaignArtifactRequirement, 5);

// Dreamcast TCustomCampaignTraits, packed to 27 bytes in the old PC file.
// Eight-by-32 records plus the five-byte carryover_artifact fill exactly
// +0x057a..+0x207e before the retail-proven carryover hero array.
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
SIZE(LegacyCampaignMapTraits, 27);

struct t_old_campaign {
    enum { CAMPAIGN_SLOTS = 8, MAP_SLOTS = 32, POOL_COUNT = 2 };

    // Dreamcast attributes the array constructor iterator in
    // adventuremapwindow.obj to CustomCampaign.h:977. Defining this
    // constructor here emits the iterator after the terrain masks and
    // before Open in both Complete (0x4013d0) and SoD 3.1 (0x41acb0).
    t_old_campaign() {}

    signed char iCurMap;                                    // +0x0000
    // Windows 0x48a377..0x48a396 promotes this byte to the campaign
    // index at +4 and the dword at +0x576 to the choice at +0x10.
    signed char iCurrentCampaign;                           // +0x0001
    bool bIsCheater;                                        // +0x0002
    unsigned char bSecretActive;                            // +0x0003
    unsigned char bCustomCampaign;                          // +0x0004
    int NumMapRegions;                                      // +0x0005
    char CampaignFilename[61];                              // +0x0009
    unsigned char bScenarioChoosable[CAMPAIGN_SLOTS];       // +0x0046
    unsigned char bMapChoosable[MAP_SLOTS];                 // +0x004e
    // Evidence: The direct bool copy lacks the test/setne a byte source would add.
    bool bMapWon[CAMPAIGN_SLOTS][MAP_SLOTS];                // +0x006e
    short iCurDays[CAMPAIGN_SLOTS][MAP_SLOTS];              // +0x016e
    short score[CAMPAIGN_SLOTS][MAP_SLOTS];                 // +0x036e
    // The reader promotes only seven of these eight completion flags.
    // SoD 0x4f5ab0 copies each bool directly.
    bool bCampaignCompleted[CAMPAIGN_SLOTS];                // +0x056e
    int briefing_choice;                                    // +0x0576
    LegacyCampaignMapTraits map_traits[CAMPAIGN_SLOTS][MAP_SLOTS]; // +0x057a
    LegacyCampaignArtifactRequirement carryover_artifact;   // +0x207a
    t_old_hero carryover_pool[POOL_COUNT][kMaxHeroesPerPlayer]; // +0x207f
    signed char carryover_pool_size[POOL_COUNT];            // +0x669f
    signed char assigned_carryover[kMaxHeroesPerPlayer];    // +0x66a1
};
SIZE(t_old_campaign, 0x66a9);
#pragma pack(pop)

} // namespace

#endif  /* HOMM3_CUSTOMCAMPAIGN_H */
