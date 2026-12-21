#ifndef HOMM3_GAME_H
#define HOMM3_GAME_H

#include "keycolor.h"
#include "playercount.h"
#include "va.h"

#include <ctype.h>
#include <map>
#include <string.h>
#include <vector>

#include "advmgr_objects.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "creaturetype_fwd.h"
#include "difficulty.h"
#include "hero.h"
#if defined(__MWERKS__)
// CodeWarrior needs the min overloads for TCheatCode::encode here.
#include "includes.h"
#else
#include "DC_precompiledheaders.h"
#endif
#include "mapcell.h"
#include "savegame.h"
#include "secondaryskill.h"
#include "smackmgr.h"
#include "struct.h"
#include "town.h"
#include "victorylossconditions.h"

// Capturing an object and rebuilding the visibility map use the same radii.
#define FLAGGED_OBJECT_VISIBILITY_RADIUS 3
#define TOWN_VISIBILITY_RADIUS 5
#define WATCHTOWER_VISIBILITY_RADIUS 20
#define COVER_OF_DARKNESS_RADIUS 20
#define OBSERVATORY_VISIBILITY_RADIUS 20  // Also the Pillar of Fire.

// Pyramids offer a spell from this level. The AI values the same pool.
const int PYRAMID_SPELL_LEVEL = 5;

// Rows in RANDTVRN.TXT and matching flags in the save.
const int RANDOM_TAVERN_RUMOUR_COUNT = 256;

// Windows saves starting with version 32 contain all eight monolith pools.
// Earlier saves carry the three original variants.
enum EMonolithPoolCount {
    LEGACY_MONOLITH_POOL_COUNT = 3,
    MONOLITH_POOL_COUNT = 8
};

// Crystal dragons pay on Monday. From Friday the AI budgets for next
// week's recruits. On Sunday the temple grants a second morale point.
enum EDayOfWeek {
    DAY_OF_WEEK_MONDAY = 1,
    DAY_OF_WEEK_FRIDAY = 5,
    DAY_OF_WEEK_SUNDAY = 7
};

const int DAYS_PER_WEEK = DAY_OF_WEEK_SUNDAY;
const int WEEKS_PER_MONTH = 4;
const int DAYS_PER_MONTH = DAYS_PER_WEEK * WEEKS_PER_MONTH;

THeroID read_hero_id(TAbstractFile* infile, int mapVersion);
THeroID load_hero_id(TAbstractFile* infile, int saveVersion);

class CObjectType;
class CObject;
class type_event_record;
class MonsterData;

// A campaign placeholder can request a particular hero. The others take
// remaining heroes in descending order of the placeholder's power rating.
//
// Evidence: Thirty SoD 3.1 container jumps fit t_hero_placeholder. Mac
// 0x95278 and 0x95798 sign-extend the owner, as do SoD 0x4f10df and
// 0x4f1653. SoD 0x4ff2df and 0x4ff2e6 compare the ratings as signed bytes.
struct t_hero_placeholder {
public:
    // read_hero_placeholder converts this map byte to eHeroNone.
    enum { HERO_ID_BY_POWER_RATING = 0xff };
    CObject* m_object;
    signed char m_owner;
    THeroID m_heroId;
    // Retail bug: Named placeholders leave this byte uninitialized, yet
    // convert_placeholders sorts the whole list by it before matching IDs.
    signed char m_powerRating;
};
SIZE(t_hero_placeholder, 0x10);

// Each random dwelling takes a faction and a level from these sources.
//
// Map object     Faction                         Level range
// 216            linked town or map mask         from map
// 217            linked town or map mask         both ends = object subtype
// 218            only the subtype's faction      from map
//
// Evidence: All 24 SoD 3.1 container jumps fit type_random_generator.
// NewfullMap::update_random_generators resolves the pair after map loading.
struct type_random_generator {
public:
    // The mask is present only when the town identifier is zero.
    int m_linkedTownIdentifier;
    short m_factionMask;
    signed char m_owner;
    signed char m_minLevel;
    signed char m_maxLevel;
    CObject* m_object;
};
SIZE(type_random_generator, 0x10);

class town;

// The map can override a hero's defaults. Each bCustom flag controls
// the corresponding group independently.
//
// Evidence: HeroExtra in Dreamcast type 0x3d89 has the same fields from
// bCustomName through bCustomArtifacts, four bytes earlier. Windows adds the
// map identifier and fits the experience flag after Name. The SoD reader at
// 0x56c9e0 zero-extends the flags but sign-extends Owner and PatrolRadius.
// type_point has byte alignment and location begins at +0x301.
struct HeroExtra {
    char Owner;
    THeroID id;
    int m_mapIdentifier;
    bool bCustomName;
    char Name[kMaxHeroNameLength + 1];
    bool m_customExperience;
    int Experience;
    bool bCustomPortraitNumber;
    unsigned char PortraitNumber;
    bool bCustomSecondarySkills;
    int NumSecondarySkills;
    char secondarySkill[kNumSecSkillsPerHero];
    char secondarySkillLevel[kNumSecSkillsPerHero];
    bool bCustomArmies;
    TCreatureType armies[armyGroup::ARMY_GROUP_SLOT_COUNT];
    short numTroops[armyGroup::ARMY_GROUP_SLOT_COUNT];
    char GroupFormation;  // Read from the map but unused here.
    bool bCustomArtifacts;
    type_artifact artifacts[kNumArtifactSlots];
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    unsigned char numInBackpack;
    type_point location;
    char PatrolRadius;  // A negative radius disables patrolling.
    bool m_hasCustomBiography;
    std::string m_biography;
    // -1 keeps the default sex for this hero.
    int m_sex;
    bool m_customSpells;
    std::bitset<kNumSpells> m_spells;
    bool m_customPrimarySkills;
    unsigned char m_primarySkills[kNumPrimarySkills];

    void initialize(THeroID heroId);
};
SIZE(HeroExtra, 0x334);

struct type_university {
    TSecondarySkill skills[UNIVERSITY_SKILL_COUNT];
};
SIZE(type_university, 0x10);

class CNetPlayerInfo;

#include "mapformat.h"

// Scenario numbers are relative to the campaign selected in savegame.h.
enum EGameScenarioOrdinal {
    GAME_SCENARIO_0 = 0,
    GAME_SCENARIO_1 = 1,
    GAME_SCENARIO_2 = 2,
    GAME_SCENARIO_3 = 3,
    GAME_SCENARIO_4 = 4,
    GAME_SCENARIO_5 = 5,
    GAME_SCENARIO_6 = 6,
    GAME_SCENARIO_7 = 7,
    GAME_SCENARIO_8 = 8,
    GAME_SCENARIO_9 = 9,
    GAME_SCENARIO_10 = 10,
    GAME_SCENARIO_11 = 11
};

enum ENewMapStartingBonus {
    NEW_MAP_BONUS_ARTIFACT = 0,
    NEW_MAP_BONUS_GOLD = 1,
    NEW_MAP_BONUS_RESOURCE = 2,
    NEW_MAP_BONUS_RANDOM = 3,
    // This extra choice shares the random bonus icon on the scenario screen.
    NEW_MAP_BONUS_NONE = 4
};

// The last slider setting has a duration of zero minutes.
enum ETurnDuration {
    TURN_DURATION_UNLIMITED = 10,
    TURN_DURATION_COUNT = TURN_DURATION_UNLIMITED + 1
};

// Offsets in bytes for the Windows player record. Production and value
// use the same seven resource indices, from wood through gold.
//
// playerData   AI       bytes   contents
//   +0xf0     +0x00      12     game attention (3 floats)
//   +0xfc     +0x0c      12     turn attention (3 floats)
//   +0x108    +0x18      28     production per turn (7 longs)
//   +0x124    +0x34       4     padding
//   +0x128    +0x38      56     resource values (7 doubles)
//   +0x160    +0x70       4     average resource value
//   +0x164    +0x74       4     average artifact value
//
// Evidence: Dreamcast type 0x3591 gives the six fields. Assignment at
// 0x58f750 copies all 120 bytes, including the internal padding, and skips
// the four bytes between m_offeredCombinations and ai. Mac needs no internal
// padding and reads the first double at player+0x11c.
struct AI {
public:
    float gameAttentionValue[3];
    float turnAttentionValue[3];
    long turnProductionResource[NUM_RESOURCES];
    double resource_value[NUM_RESOURCES];
    int average_resource_value;
    float turnValueOfAvgArtifact;
};
SIZE(AI, 0x78);

// Each player has a list of active hero IDs and two tavern offers.
//
// Evidence: Dreamcast playerData (0x1c50) uses one byte for currHero.
// Windows uses four, plus a larger shipyards vector and an extra bitset.
// The byte-aligned type_point puts puzzle_guess at +0x39.
// playerData::Init initializes eight hero IDs and clears 72 town IDs.
class playerData {
public:
    // The tavern refuses to hire another hero once this list fills.
    enum {
        HERO_SLOT_COUNT = kMaxHeroesPerPlayer,
        TAVERN_RECRUIT_COUNT = 2,
        // Number of town IDs stored per player in a save.
        TOWN_SLOT_COUNT = 72
    };
    signed char color;
    signed char numHeroes;
    int currHero;  // +0x04, -1 when no hero is selected.
    THeroID heroes[HERO_SLOT_COUNT];
    // Shared by all the player's taverns.
    THeroID recruits[TAVERN_RECRUIT_COUNT];
    unsigned char startingNumHeroes;  // +0x30
    int personality;  // +0x34
    signed char extraPuzzlePieces;  // +0x38
    type_point puzzle_guess;
    signed char iDeathCountDown;  // +0x3d
    signed char numTowns;  // +0x3e
    signed char currTown;  // +0x3f, -1 when no town is selected.
    signed char towns[TOWN_SLOT_COUNT];  // +0x40
    unsigned char placement_help_enabled;  // +0x88
    std::vector<type_point> shipyards;
    long resources[NUM_RESOURCES];
    unsigned long MysticalGardenFlags;  // +0xb8
    unsigned long MagicSpringFlags;  // +0xbc
    unsigned long DeadGuyFlags;  // +0xc0
    unsigned long LeanToFlags;  // +0xc4
    unsigned long dpid;
    // SetName copies at most twenty bytes, leaving the last byte untouched.
    char cName[kMaxPlayerNameLength + 1];
    bool isLocal;  // +0xe1
    bool isHuman;  // +0xe2
    int quickCombat;  // +0xe4
    // Each combination is offered only once. The game sets its bit before
    // prompting, so a refusal also prevents a second offer.
    std::bitset<kNumCombinationArtifacts> m_offeredCombinations;  // +0xe8

    playerData();
    AI ai;  // +0xf0
    int load(TAbstractFile* infile, int saveVersion);
    bool IsHuman() const;
    int save(TAbstractFile* outfile);
    bool add_garrison_hero(town* our_town);
    bool HasMobileHero();
    THeroID NextHero();
    int NextTown();
    int NumOfGivenArtifact(TArtifact iWhichArtifact) const;
    int FindHero(int id) const;
    int FindTown(int id) const;
    int BuildingsOwned(int townType, int buildingId, int mageLevel);
    bool IsLocalHuman() const;
    char* GetName();
    void SetName(char* cNewName);
    void AssignNetInfo(CNetPlayerInfo* pNetPlayerInfo);
    void GetNetInfo(CNetPlayerInfo* pNetPlayerInfo);
    void ClearNetInfo();
    // A player can have only one Capitol across all towns.
    bool HasCapitol();
    void Init();
    bool hasGivenArtifact(TArtifact artifact);
    void guess_grail_location(long player_id);
};
SIZE(playerData, 360);

// A player slot pairs a hero ID with a custom name. The map byte 0xff
// becomes eHeroNone. Portrait overrides are stored separately.
//
// Evidence: Thirty SoD 3.1 container and member jumps fit t_hero_identity.
// The player-slot destructor destroys the string at +4 every 20 bytes.
struct t_hero_identity {
public:
    THeroID m_heroId;
    std::string m_name;
};
SIZE(t_hero_identity, 0x14);

// Shared by the scenario list, the loaded map and the saved-game header.
class CMapHeaderData {
public:
    class TPlayerSlotAttributes {
    public:
        unsigned char CanBeHuman;
        unsigned char CanBeComputer;
        // The copy constructor at 0x45da70 skips padding at +2, +0xd and +0x19.
        int AIStrategy;
        // One allowed-town bit per faction, including Conflux.
        unsigned short legal_alignments;
        unsigned char HasRandomAlignment;
        unsigned char GenerateHero;
        // The map supplies a location only for players with a main town.
        // On Restoration of Erathia maps the town type stays eTownNeutral.
        //
        // Evidence: The slot reader expands the signed type byte at +0x10.
        // CreateTownHeroes decodes CastleLoc at +0x14 in each 0x44-byte slot.
        bool m_hasMainTown;
        TTownType m_mainTownType;
        type_point CastleLoc;
        signed char hasRandomHero;
        THeroID nonRandomHeroId;
        THeroID nonRandomHeroCustomPortrait;
        char nonRandomHeroCustomName[kMaxHeroNameLength];
        int m_numPlaceholders;
        std::vector<t_hero_identity> m_heroes;

        VA(0x0045a950, 0x3F)
        DC_ADDRESS(0x05ac3c, 0x44)
        MAC_ADDRESS(0x067194, 0x80)
        DC_LOC(234, 13)
        TPlayerSlotAttributes()
        {
            CanBeHuman = 0;
            CanBeComputer = 0;
            AIStrategy = -1;
            legal_alignments = 0;
            HasRandomAlignment = 0;
            GenerateHero = 0;
            hasRandomHero = 0;
            nonRandomHeroId = eHeroNone;
            nonRandomHeroCustomPortrait = eHeroNone;
            nonRandomHeroCustomName[0] = 0;
            m_numPlaceholders = 0;
        }

        // NewSMapHeader::Read delegates the version-specific slot fields here.
        void read(TAbstractFile* infile, int mapVersion);
    };

    // The map key supplies the hero ID. A portrait of eHeroNone retains
    // that hero's own portrait.
    //
    // Evidence: SoD 0x54ab40 takes the name and player mask by value.
    class t_hero_customization {
    public:
        THeroID m_portrait;
        std::string m_name;
        std::bitset<kNumPlayers> m_players;
        VA(0x004c4cc0, 0x130)
        MAC_ADDRESS(0x0db644, 0x48)
        t_hero_customization(THeroID portrait, std::string name,
                             std::bitset<kNumPlayers> availability)
            : m_portrait(portrait), m_name(name), m_players(availability)
        {
        }
    };

    int iVersion;
    unsigned char IsPlayable;
    unsigned char iDifficulty;
    unsigned char numPlayers;
    unsigned char minNumHumanPlayers;
    unsigned char maxNumHumanPlayers;
    unsigned char lastTownNameAssigned;
    unsigned char mapHasNotBeenSaved;
    unsigned char m_maxHeroLevel;
    char numTeams;
    char teamInfo[kNumPlayers];
    // The copy constructor at 0x5904f0 skips alignment at +0x15 and +0x1d.
    int Size;
    bool HasTwoLayers;
    // The Mac element walk at 0x68f40 supports a vector of enum values.
    std::vector<THeroID> m_placeholders;
    VictoryConditionStruct m_victoryCondition;
    LossConditionStruct m_lossCondition;
    TPlayerSlotAttributes PlayerSlotAttributes[kNumPlayers];
    // The base header owns this map.
    //
    // Evidence: The constructor at 0x45a990 creates the tree at
    // +0x2c0 before NewSMapHeader constructs either string.
    std::map<THeroID, t_hero_customization> m_heroPlayerSetups;

};
SIZE(CMapHeaderData, 0x2d0);
SIZE(CMapHeaderData::t_hero_customization, 0x18);
SIZE(CMapHeaderData::TPlayerSlotAttributes, 0x44);

class NewSMapHeader : public CMapHeaderData {
public:
    std::string Name;
    std::string Description;
    std::bitset<kNumHeroes> m_availableHeroes;
    int Get(const char* directory, const char* filename, int campaignMap);
    int Read(TAbstractFile* infile, int campaignMap);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);
    // Map strings carry a four-byte length. Saved strings use two bytes.
    static int readString(TAbstractFile* infile, std::string& s);
    int readVictoryCondition(char type, TAbstractFile* infile);
    int readLossCondition(char type, TAbstractFile* infile);
    int saveVictoryCondition(char type, TAbstractFile* outfile);
    // Saves older than version 25 need their campaign hero IDs remapped.
    int loadVictoryCondition(char type, TAbstractFile* infile,
                             int saveVersion);
    int saveLossCondition(char type, TAbstractFile* outfile);
    int loadLossCondition(char type, TAbstractFile* infile, int saveVersion);

    VA(0x0045a7a0, 0x1A3)
    DC_ADDRESS(0x05ac80, 0x70)
    MAC_ADDRESS(0x067648, 0x104)
    DC_LOC(287, 22)
    NewSMapHeader()
    {
        iVersion = 0;
        iDifficulty = GAME_DIFFICULTY_EASY;
        numPlayers = 0;
        minNumHumanPlayers = 0;
        maxNumHumanPlayers = 0;
        lastTownNameAssigned = 0;
        mapHasNotBeenSaved = 0;
        // Dead in retail (never read; SoD 3.1 /Od 0x4a5ff0, unconfirmed in Complete):
        // The constructor writes a local int and byte. Their names are unknown.
        int unusedIndex = -1;
        bool unusedFlag = false;
        Name = "";
        Description = "";
    }

    // Replace the base header and both strings. The hero availability
    // mask in this derived class stays intact.
    //
    // Evidence: Dreamcast copied the base with memcpy. The Windows base
    // contains vectors and a map, so its assignment copies each member.
    DC_ADDRESS(0x14741c, 0x50)
    DC_LOC(311, 6)
    void AssignData(CMapHeaderData* pData, char* sName, char* sDesc)
    {
        static_cast<CMapHeaderData&>(*this) = *pData;
        Name = sName;
        Description = sDesc;
    }

    // Dreamcast declares the reverse operation. No body is known.
    void GetData(CMapHeaderData* pData, char* sName, char* sDesc);
};
SIZE(NewSMapHeader, 0x304);

// Per-town overrides read from the map.
struct TownExtra {
    // A std::string replaces the 13-byte name cleared by Dreamcast.
    DC_ADDRESS(0x0f4af0, 0x48)
    DC_LOC(377, 4)
    TownExtra() {}
    int m_mapIdentifier;
    char playerOwner;
    char bCustomBuildings;
    // The map stores six bytes per mask.
    __int64 BuildingBuiltMask;
    __int64 BuildingDisabledMask;
    char HasFort;
    char bCustomArmies;
    armyGroup townArmy;
    char bCustomName;
    std::string cName;
    // Windows widens the one-byte Dreamcast town type to four bytes.
    int townType;
    char bIsGrouped;
    // The first mask forbids spells in the guild. The second requires them.
    std::bitset<kNumSpells> SpellDisabledMask;
    std::bitset<kNumSpells> m_fixedSpells;
};
SIZE(TownExtra, 0x88);

// A dwelling holds up to four creature types and one shared guard army.
// GetGeneratorId looks it up by the trigger square at +0x54.
class generator {
public:
    signed char genClass;  // +0x00
    signed char genType;  // +0x01
    TCreatureType type[GENERATOR_CREATURE_SLOTS];  // +0x04  (DC 0x1CF0, 16 B)
    // Each creature type has a separate population.
    short population[GENERATOR_CREATURE_SLOTS];
    armyGroup guards;  // +0x1c
    unsigned char mapX;  // +0x54
    unsigned char mapY;  // +0x55
    unsigned char mapZ;  // +0x56

    generator();
    void Initialize(long new_owner);

    DC_ADDRESS(0x01feac, 0xe)
    DC_LOC(419, 3)
    inline long get_owner() const { return playerOwner; }
    bool load(TAbstractFile* infile);
    // SoD 0x539430 and 0x539610 emit remove_bonus and set_owner in
    // source order even though Windows optimization expands both calls.
    void remove_bonus();
    bool save(TAbstractFile* outfile);
    void set_owner(long owner);
    void update_bonus();

protected:
    signed char playerOwner;  // +0x57
    signed char town_id;  // +0x58

public:
    void Grow(bool addGuards);

};
SIZE(generator, 0x5c);

// Mines and lighthouses share one ownership list. SaveMinePool writes
// three status bytes, the guard army and the trigger coordinates.
class mine {
public:
    // Lighthouses count toward sea movement and appear in the overview.
    enum EMineType {
        MINE_TYPE_LIGHTHOUSE = 100
    };
    signed char playerOwner;
    signed char type;
    // start_map gives abandoned mines their guards.
    unsigned char is_abandoned;
    armyGroup m_guards;
    unsigned char mapX;
    unsigned char mapY;
    unsigned char mapZ;

    DC_ADDRESS(0x0bce00, 0x52)
    DC_LOC(458, 2)
    mine()
        : playerOwner(NO_PLAYER), type(-1), is_abandoned(0)
    {
        mapX = -1;
        mapY = -1;
        mapZ = -1;
        m_guards.Initialize();
    }
};
SIZE(mine, 0x40);

struct SGameSetupOptions {
    signed char color[kNumPlayers];
    signed char handicap[kNumPlayers];
    TTownType alignment[kNumPlayers];
    signed char playerPos[kNumPlayers];
    signed char difficulty;
    // NewSMapHeader::Get receives the directory and filename separately.
    //
    // Evidence: Dreamcast uses a single 351-byte buffer.
    char cFilename[GAME_FILENAME_SIZE];
    char m_path[GAME_DIRECTORY_SIZE];
    // -1 marks a slot that cannot switch to computer control.
    signed char canFlipFromToComputer[kNumPlayers];
    signed char curSelectedPlayer;
    signed char bThisFileInitialized;
    signed char initializationNumHumans;
    signed char turnDuration;
    THeroID startingHero[kNumPlayers];
    signed char startingBonus[kNumPlayers];
    int save(TAbstractFile* outfile);

    VA(0x0045ac20, 0xD2)
    DC_ADDRESS(0x05ad18, 0xb8)
    MAC_ADDRESS(0x067430, 0x168)
    DC_LOC(546, 23)
    SGameSetupOptions()
    {
        for (int i = 0; i < kNumPlayers; ++i) {
            color[i] = i;
            handicap[i] = NEW_MAP_HANDICAP_NONE;
            alignment[i] = TTownType(i % kNumTownTypes);
            playerPos[i] = i;
            canFlipFromToComputer[i] = i;
            startingHero[i] = eHeroNone;
            startingBonus[i] = NEW_MAP_BONUS_RANDOM;
        }
        difficulty = GAME_DIFFICULTY_EASY;
        turnDuration = TURN_DURATION_UNLIMITED;
        memset(cFilename, 0, sizeof(cFilename));
        memset(m_path, 0, sizeof(m_path));
        curSelectedPlayer = 0;
        bThisFileInitialized = 0;
        initializationNumHumans = 0;
    }
    int load(TAbstractFile* infile, int saveVersion);
};
SIZE(SGameSetupOptions, 0x1cc);

#include "gameversion.h"

// A new map can request the default product. Saved headers carry
// the resolved game type, using the editor's three product numbers.
// Complete is an installation that supports all three.
enum type_game_type {
    GAME_TYPE_DEFAULT = -1,
    GAME_TYPE_ROE = GAME_VERSION_ROE,
    GAME_TYPE_AB = GAME_VERSION_AB,
    GAME_TYPE_SOD = GAME_VERSION_SOD
};

// A saved header contains enough information to display a game and
// restore player assignments before the world is loaded.
//
// Evidence: SoD 0x53f330, 0x5414c0, 0x689060 and 0x66b210 support the
// Windows name t_save_game_header. The earlier type was SavedGameHeader.
class t_save_game_header {
public:
    // The H3SVG or H3SVC signature occupies eight bytes before the version.
    char id[8];
    int version;
    type_game_type m_gameType;
    NewSMapHeader m_mapHeader;
    SGameSetupOptions m_mapSetup;
    // This flag takes one byte in memory and two in the file.
    bool m_campaignGame;
    // The generated assignment skips padding up to +0x4e4.
    t_campaign_state m_campaign;
    std::string m_fileName;
    int m_difficultyRating;
    int m_numDeadPlayers;
    char m_playerDead[kNumPlayers];
    int m_wasHuman[kNumPlayers];
    int m_currentPlayer;
    int get_version() const;
    type_game_type get_game_type() const;
    const NewSMapHeader& get_map_header() const;
    const SGameSetupOptions& get_setup() const;
    const char* get_player_dead() const;
    const int* get_was_human() const;
    t_save_game_header();
    void reset();
    int save(TAbstractFile* outfile);
    int load(TAbstractFile* infile);
    void setup();
};
SIZE(t_save_game_header, 0x5a4);

// UpdateGameVars uses both tables to restore the player slots.
//
// Evidence: SoD 0x678ef0 supports a plain char pointer return for
// get_player_dead. The get_was_human getter is at 0x678f20.
inline const char* t_save_game_header::get_player_dead() const { return m_playerDead; }
inline const int* t_save_game_header::get_was_human() const { return m_wasHuman; }

// Evidence: SoD keeps all four out of line at 0x5414a0, 0x676850, 0x678b80 and 0x678ba0.
inline int t_save_game_header::get_version() const { return version; }
inline type_game_type t_save_game_header::get_game_type() const { return m_gameType; }
inline const NewSMapHeader& t_save_game_header::get_map_header() const { return m_mapHeader; }
inline const SGameSetupOptions& t_save_game_header::get_setup() const { return m_mapSetup; }

// Both merchants stock three treasure, three minor and one major artifact.
//
// Evidence: the two shop and university extents as enum members or
// integral consts here change TCampaignBrief and OnKillFocus in VC6.
#define MARKET_ARTIFACT_COUNT 7
struct TBlackMarket {
public:
    TArtifact artifacts[MARKET_ARTIFACT_COUNT];
};
SIZE(TBlackMarket, 0x1c);

struct Sign {
    unsigned char hasText;
    std::string signText;

    DC_ADDRESS(0x0bce54, 0x28)
    DC_LOC(578, 1)
    Sign() : hasText(0) {}
};
SIZE(Sign, 0x14);

enum type_action_type {
    const_initialization_action = 0,
    const_normal_action = 1,
    const_remote_action = 2,
    const_recorded_action = 3
};

// A garrison stores its owner, army and trigger square.
class garrison {
public:
    signed char playerOwner;
    armyGroup garrisonArmy;
    // A computer hero checks this flag before taking troops.
    //
    // Evidence: AI_enter_garrison checks +0x3c. The map coordinates
    // start one byte later than on Dreamcast in the same 64 bytes.
    unsigned char m_removableTroops;
    unsigned char mapX;
    unsigned char mapY;
    unsigned char mapZ;
};
SIZE(garrison, 0x40);

// A quest identifies its monster by the number in the map file.
// add_monster pairs that number with the monster's map position.
//
// Evidence: The SoD constructor at 0x558d80 and 24 container jumps fit
// the namespace-scope name type_monster_link.
struct type_monster_link {
    int m_identifier;
    type_point m_point;
};
SIZE(type_monster_link, 8);

#include "adventure_info.h"

// Default positions for a stack inspection and the shorter creature view.
enum EArmyViewPosition {
    VIEW_ARMY_X = 119,
    VIEW_ARMY_Y = 20,
    VIEW_CREATURE_Y = 32
};

class game;
// Current game and the player whose turn it is.
extern game* gpGame;
extern playerData* gpCurPlayer;

class game {
public:
    // Current map and save formats. Each reader handles older versions too.
    enum { MapVersion = MAP_FORMAT_SHADOW_OF_DEATH, SavedGameVersion = 42 };

    game();
    ~game();
    struct TRumour {
        std::string RumourText;
        unsigned char Unavailable;
    };
    // No Windows use is known.
    //
    // Evidence: Dreamcast names this pointer.
    heroWindow* newGameWin;
    // A draw marks a spell as allocated. When the pool runs out, only
    // spells permitted by the scenario return to it.
    //
    // Evidence: SoD 0x4ae6f0 clears both arrays with the same fill_n
    // specialization used for hero spells, artifacts and rumours.
    bool spellAllocInfo[kNumSpells];
    bool m_spellDisabledInfo[kNumSpells];
    // Show the warning about a town that cannot build the Grail only once.
    bool bGrailAsked;
    std::vector<TownExtra> townExtraPool;
    // Map overrides indexed by hero ID, including heroes still in the pool.
    HeroExtra heroExtraPool[kNumHeroes];
    short difficultyRating;
    t_campaign_state sCampaign;  // +0x1f458
    signed char bNewCampaignStarted;
    // Transfers, autosaves and player-exit saves leave this name unchanged.
    // Loading a game restores it from the saved header.
    //
    // Evidence: All four Dreamcast game records give cGameFilename[351].
    // The Windows field fills +0x1f4d5 through +0x1f633 inclusive.
    char cGameFilename[GAME_PATH_SIZE];
    signed char numPlayers;
    signed char numDeadPlayers;
    signed char playerDead[kNumPlayers];
    // Days, weeks and months all count from one.
    unsigned short day;
    unsigned short week;
    unsigned short month;
    char cUniqueSystemID[kNumPlayers][4];
    TArtifact marketArtifacts[MARKET_ARTIFACT_COUNT];
    // Each black market stores its index in the map cell.
    typedef std::vector<TBlackMarket> BlackMarketList;
    BlackMarketList BlackMarkets;
    short ultimateX;
    short ultimateY;
    unsigned char ultimateZ;
    unsigned char ultimateRadius;
    unsigned char ultimateValid;
    // start_map selects the product. A saved header restores it.
    type_game_type iGameType;

    signed char bIsCheater;
    bool is_tutorial;

    // Windows layout inside game, in bytes. Player and hero records are
    // embedded. Towns live in a separate array owned by the vector.
    //
    // +0x1f6a0  +----------------------+ 0x1cc
    //           | setup options        |
    // +0x1f86c  +----------------------+ 0x304
    //           | map header           |
    // +0x1fb70  +----------------------+ 0xf60
    //           | world map            |
    // +0x20ad0  +----------------------+ 8 * 0x168
    //           | player records       |
    // +0x21610  +----------------------+ 0x10
    //           | town vector          |----> towns (0x168 bytes each)
    // +0x21620  +----------------------+ 156 * 0x492
    //           | hero records         |
    // +0x4df18  +----------------------+
    SGameSetupOptions sSetup;
    NewSMapHeader sMapHeader;
    NewfullMap worldMap;
    playerData player[kNumPlayers];
    std::vector<town> townPool;
    hero heroPool[kNumHeroes];
    signed char heroAllocInfo[kNumHeroes];  // +0x4df18
    // One bit per player position eligible to receive this hero.
    std::bitset<kNumPlayers> m_heroPoolMap[kNumHeroes];  // +0x4dfb4
    // The random pool tracks both previous draws and permanent exclusions.
    // GetRandomArtifactId resets exhausted classes from reservedArtifactInfo,
    // keeping the current exclusions out of the draw.
    //
    // Evidence: SoD passes these elements through the same logical_or<bool>
    // as the hero spell list at 0x565b70.
    bool artifactAllocInfo[kNumArtifacts];
    bool reservedArtifactInfo[kNumArtifacts];

private:
    unsigned char InfoFlags[MaxInfoFlags];

public:
    unsigned char GuardFlags[KEY_COLOR_COUNT];
    unsigned short cartographerMask[3];
    unsigned char cartographerFlags[3];
    std::vector<Sign> signPool;  // +0x4e378
    std::vector<mine> minePool;  // +0x4e388
    std::vector<generator> generatorPool;  // +0x4e398
    std::vector<garrison> garrisonPool;  // +0x4e3a8
    std::vector<boat> boatPool;  // +0x4e3b8
    std::vector<type_university> university_pool;  // +0x4e3c8
    std::vector<type_creature_bank> creature_banks;  // +0x4e3d8
    // SetupPuzzlePieces reads the obelisk count as a signed byte.
    char numObelisks;
    // Each obelisk records one visit bit per player.
    char obeliskPool[MAX_OBELISKS_ON_MAP];
    char cCurRumour[0x12d];  // +0x4e419
    bool rumourAllocInfo[RANDOM_TAVERN_RUMOUR_COUNT];  // +0x4e546
    typedef std::vector<TRumour> TRumourList;
    TRumourList MapRumours;  // +0x4e648
    bool m_ssDisabled[kNumSecSkills];
    heroWindow* armyWindow;
    // InitVars resets viewFrame just before selecting test.h3m on
    // Dreamcast and in the Windows EarlySetup expansion.
    int viewFrame;

    NewfullMap* GetWorldMapData();
    type_point find_monster(int identifier);
    THeroID GetStartingHeroId(TTownType alignment, int playerPos,
                          int mapPosition);
    int Scan(signed char* whichList, int start, int length);
    int RandomScan(signed char* whichList, int start, int length,
                   signed char scanValue);
    int get_new_boat_id();
    int CreateBoat(int x, int y, int z, int owner,
                   bool bIsRemoteMove, signed char type);
    THeroID GetNewHeroId(int playerPos, THeroClass excluded,
                        bool prefer_alignment,
                        THeroClass preferredClass);
    void rehomeCampaignHeroSetup(THeroID heroId);
    type_point get_puzzle_origin() const;
    int GetHeroId(type_point hero_location);
    int HeroIDToHeroPos(playerData* pPlayer, int id);
    int TownIDToTownPos(playerData* pPlayer, int id);
    boat* GetHeroBoat(int id, bool occupied);
    int GetTownId(int x, int y, int z);
    int GetMineId(int x, int y, int z);
    int MineTypesOwned(int iWhichPlayer, int iMineType);
    int GetGeneratorId(int x, int y, int z);
    int GetGarrisonId(int x, int y, int z);
    int GetBoatsBuilt();
    void SetRandomHeroArmies(int iHero, bool bCheat,
                             bool minimal);
    int GetRandomNumTroops(int whichMon);
    TArtifact GetRandomArtifactId(int ArtifactClass);
    // With countOnly clear the game also rerolls puzzlePiecesRemoved.
    int SetupPuzzlePieces(int whichPlayer, int countOnly);
    void GiveArmy(armyGroup* thisMonInfo, int iMonType,
                  int iMonNum, int slot);
    int ExperienceValueOfStack(const armyGroup* whichGroup,
                               const hero* whichHero);
    void SetupTowns();
    void CheckHeroConsistency();
    void InsertObject(int x, int y, int z, TAdventureObjectType objType,
                      int objectIndex, int extraInfo);
    void SetupNetPlayerNames();
    void SetupDynamicStuff(int bUpdate, int bForceUpdate);
    void SetupNewOverviewType(int iWhichType,
                              bool bUpdate);
    int ProcessIconSelect(int codeY, bool bRightMouse);
    bool IsLocalHuman(int gamePos) const;
    char* GetPlayerName(int gamePos);
    playerData* GetLocalPlayer();
    int GetLocalPlayerGamePos() const;
    int GetGamePosFromDPID(unsigned long dpid) const;
    int GetLastHuman() const;
    bool IsLastHuman(int gamePos) const;
    bool IsMultiplayer() const;
    SpellID GetRandomSpell(std::bitset<MAX_SPELL_LEVEL> spellLevels);
    SpellID GetRandomSpell(const int spell_level);
    // Human players may have a preselected hero in this optional array.
    // Dreamcast's version had no argument.
    void CreateTownHeroes(THeroID* startingHeroIds);
    static int saveString(TAbstractFile* outfile, std::string& s);
    static int loadString(TAbstractFile* infile, std::string& s);

private:
    int LoadRumours(TAbstractFile* infile);
    int SaveRumours(TAbstractFile* outfile);
    int LoadSignPool(TAbstractFile* infile);
    int SaveSignPool(TAbstractFile* outfile);

public:
    bool is_human_ally(int player_number) const;
    TTownType get_creature_alignment(TCreatureType creature) const;
    TTownType get_alignment(int player_id) const;
    void ClaimShipyard(type_point location, int newPlayerOwner);
    void ClaimTown(int townId, int newPlayerOwner,
                   bool bIsRemoteMove,
                   bool check_end_game);
    void ClaimMine(int mineId, int newPlayerOwner,
                   type_action_type action_type);
    void ClaimGenerator(int generatorId, int newPlayerOwner);
    void ClaimGarrison(int garrisonId, int newPlayerOwner);
    void clear_event_records(char player_id);
    type_point get_underground_gate_exit(const NewmapCell* cell) const;
    bool get_random_lith_exit(long color, type_point& result) const;
private:
    bool get_random_lith(const std::vector<type_point>& points,
                                  type_point& result, long cell_type,
                                  long excluded) const;
public:
    bool get_random_lith(long color, long excluded,
                                  type_point& result) const;
    bool get_random_whirlpool(long excluded, type_point& result) const;
    void record_claim_mine(long id, long new_owner);

    void record_claim_town(long id, long new_owner);
    void record_erase_object(NewmapCell* cell, type_point point);
    void record_show_boat(boat* current_boat, type_point point);
    void calculate_production();
    short get_base_map_score() const;
    short get_current_turn() const;
    short get_map_score() const;
    void PerDay();
    void PerWeek();
    void PerMonth();
    void SetVisibility(const int startX, const int startY, const int z,
                       const int whichPlayer, int range,
                       bool remote_move);
    // The Cover of Darkness hides this area again.
    void ResetVisibility(int start_x, int start_y, int z,
                         int whichPlayer, int range);
    void ResetAllPlayerVisibility();
    void TurnOnAIMusic();
    void TurnOffAIMusic();
    void SetupAdjacentMons();
    void ShowComputerScreen();
    // Hotseat shows the turn banner before handing control to another player.
    void WaitForPlayer(char* cText, int iPlayer);
    int TransmitSaveGame(int iToWho, int thisPlayerDead,
                         bool inGame, bool makeOrig);
    int ReceiveSaveGame(int iFileSize, int iFullGameCRC, int iFromWho,
                        bool inGame, bool isDiff);
    void DoNewTurn();
    void ShowHeroesLogo();
    void SetMapSize(int width, int height);
    void CheckForTimeEvent();
    void GiveTimeEventReward(const TTimedEvent& thisEvent);
    void CheckForTownEvent();
    void GiveTownEventReward(const TTownEvent& thisEvent);
    bool IsHuman(int gamePos) const;

private:
    int LoadMinePool(TAbstractFile* infile, int saveVersion);

public:
    void add_monster(int identifier, type_point point);

private:
    int LoadGarrisonPool(TAbstractFile* infile, int saveVersion);
    int LoadTownPool(TAbstractFile* infile, int saveVersion);
    int LoadPlayerData(TAbstractFile* infile, int saveVersion);
    int LoadHeroPool(TAbstractFile* infile, int saveVersion);

public:
    int LoadGame(const char* filename, int bIsOrigData, int bIsQuickLoad);
    bool SaveGame(const char* filename, bool bDetermineSuffix,
                  bool bCampaignWinMode, bool compressIt, bool xferFile);

private:
    int Load(TAbstractFile* infile);
    int LoadBlackMarkets(TAbstractFile* infile);
    int SaveBlackMarkets(TAbstractFile* outfile);
    int SaveMinePool(TAbstractFile* outfile);
    int SaveGarrisonPool(TAbstractFile* outfile);
    int LoadBoatPool(TAbstractFile* infile);
    int SaveBoatPool(TAbstractFile* outfile);
    int LoadObeliskPool(TAbstractFile* infile);
    int SaveObeliskPool(TAbstractFile* outfile);
    int SavePlayerData(TAbstractFile* outfile);
    int SaveTownPool(TAbstractFile* outfile);
    int SaveHeroPool(TAbstractFile* outfile);

public:
    void ValidateVictoryLossConditions(bool check_map_locations);
    void GiveTroopsToNeutralTown(int iTownId);
    void GiveTroopsToNeutralTowns();
    void SetupOrigData();
    void start_map(TAbstractFile& mapFile, THeroID* playerHeroFaces,
                   t_scenario* campaignContext, type_game_type gameType);
    bool NewMap(const char* mapPath, const char* mapName,
                THeroID* playerHeroFaces, type_game_type gameType);
    void SetupFirstPlayer();
    bool load_map(TAbstractFile& mapFile);
    void applyMapHeaderAvailability();
    void readMapHeroSetups(TAbstractFile* mapFile, int mapVersion);

    void set_recruits();
    void RandomizeHolyGrail();
    void RandomizeEvents();
    void ProcessOnMapTowns();
    void ProcessOnMapHeroes();
    void InitRandomArtifacts();

private:
    void match_underground_gates();
    void randomize_university(NewmapCell* cell);

    void set_weekly_recruits(int playerPos);

public:
    void RandomizeHeroPool();

private:
    void clear_recruits(THeroID recruits[playerData::TAVERN_RECRUIT_COUNT]);

public:
    void replace_recruit(int playerPos, long recruitSlot);
    bool GrowCoverOfDarkness();
    void initialize_new_game(int difficulty, int campaignMap,
                             NewSMapHeader* psMapHeaderDefault, TAbstractFile* infile);
    void ResetGame(int difficulty, int campaignMap, NewSMapHeader* defaultMapHeader);

private:
    int Save(TAbstractFile* outfile);
    void SetCannedRumour();
    void SetMapRumour();
    void SetSpecialRumour();

public:
    void clear_event_records();
    void record_show_hero(hero* current_hero, char owner, type_point location,
                          bool is_boat);
    void ProcessRandomObjects();
    TCreatureType GetRandomMonster(int minLevel, int maxLevel);
    int ComputeDailyGold(int iWhichPlayer, bool include_silo);
    void CancelComputerScreen();

    void SetupNewRumour();

    void MakeTerrainVisible(int whichPlayer, unsigned short visMask);
    // Change the map sprite after resolving a random object or losing a Capitol.
    void ConvertObject(NewmapCell* tempCell);

    void SetMarketArtifacts();
    void SetSummoningGenerators();

    void record_hide_boat(boat* current_boat, bool occupied,
                          THeroID occupyingHero);
    void record_move(hero* current_hero, int direction,
                     type_point destination);
    void record_player_death(char player_id);
    void record_teleport(hero* current_hero, type_point destination);
    void ShowLuckInfo(hero* thisHero, int iMBType);
    void ShowMoraleInfo(hero* thisHero, int iMBType);
    void record_hide_hero(hero* current_hero, char old_owner, bool townGarrison);

    VA(0x005296d0, 0x37)
    DC_ADDRESS(0x01febc, 0x40)
    DC_LOC(785, 10)
    bool OnSameTeam(int player1, int player2) const
    {
        if (player1 < 0 || player2 < 0)
            return false;
        return sMapHeader.teamInfo[player1] == sMapHeader.teamInfo[player2];
    }
    // The four original elementals have no upgrades in Restoration of Erathia.
    bool is_base_creature_type(TCreatureType creature) const
    {
        if (iGameType == GAME_TYPE_ROE && isBaseElemental(creature))
            return false;
        return ::IsBaseCreature(creature);
    }

    VA(0x00529710, 0x34)
    TCreatureType get_upgraded_creature_type(TCreatureType creature) const
    {
        if (iGameType == GAME_TYPE_ROE && isBaseElemental(creature))
            return eCreatureNone;
        return ::UpgradedCreatureType(creature);
    }
    TCreatureType get_base_creature_type(TCreatureType creature) const
    {
        if (iGameType == GAME_TYPE_ROE
            && (creature == eCreatureIceElemental
                || creature == eCreatureStormElemental
                || creature == eCreatureMagmaElemental
                || creature == eCreatureEnergyElemental))
            return eCreatureNone;
        return ::get_base_creature(creature);
    }

    // Dreamcast lists both next to IsHumanTeam. The return types are
    // inferred from the matching type record. No bodies have been found.
    bool IsLocalHumanTeam(int teamNum) const;
    bool IsLivingTeam(int teamNum) const;

    // One human player makes the entire team human.
    VA(0x0042b9e0, 0x45)
    DC_ADDRESS(0x037f64, 0x58)
    MAC_ADDRESS(0x02d3e4, 0x94)
    DC_LOC(839, 12)
    bool IsHumanTeam(int teamNum) const
    {
        if (teamNum >= 0) {
            for (int playerPos = 0; playerPos < kNumPlayers; ++playerPos) {
                if (sMapHeader.teamInfo[playerPos] == teamNum
                    && gpGame->IsHuman(playerPos))
                    return true;
            }
        }
        return false;
    }

    // A negative team is neither human nor computer.
    DC_ADDRESS(0x0bce7c, 0x38)
    DC_LOC(856, 7)
    inline bool IsComputerTeam(int teamNum) const
    {
        if (teamNum < 0)
            return false;
        return !IsHumanTeam(teamNum);
    }

    // Preserve negative player numbers as team sentinels.
    //
    // Evidence: Dreamcast places both returns in nested scopes. VC6
    // expands different callers if the else block is flattened.
    VA(0x004a5960, 0x16)
    DC_ADDRESS(0x037fbc, 0x1c)
    DC_LOC(865, 8)
    int GetTeam(int playerNum) const
    {
        if (playerNum < 0) {
            return playerNum;
        } else {
            return sMapHeader.teamInfo[playerNum];
        }
    }

    // Return the player bits for everyone on this team, including playerNum.
    DC_ADDRESS(0x08f270, 0x58)
    DC_LOC(877, 16)
    unsigned char GetTeamMask(int playerNum) const
    {
        unsigned char mask = 0;
        if (playerNum >= 0 && playerNum < kNumPlayers) {
            int team = GetTeam(playerNum);
            for (int i = 0; i < kNumPlayers; ++i) {
                if (sMapHeader.teamInfo[i] == team)
                    mask |= 1 << i;
            }
        }
        return mask;
    }

    // The player counts as an ally too.
    DC_ADDRESS(0x169c0c, 0x54)
    MAC_ADDRESS(0x1b840c, 0x138)
    DC_LOC(897, 16)
    unsigned char GetNumAllies(int playerNum) const
    {
        unsigned char numAllies = 0;
        if (playerNum >= 0 && playerNum < kNumPlayers) {
            int team = GetTeam(playerNum);
            for (int i = 0; i < kNumPlayers; ++i) {
                if (sMapHeader.teamInfo[i] == team)
                    ++numAllies;
            }
        }
        return numAllies;
    }

    // Credit the whole team when one member visits the object.
    DC_ADDRESS(0x09ca1c, 0x68)
    DC_LOC(917, 12)
    void SetInfoFlag(const enum GlobalInfoFlags flag, const int playerNum)
    {
        if (playerNum >= 0 && playerNum < kNumPlayers) {
            int team = GetTeam(playerNum);
            for (int i = 0; i < kNumPlayers; i++) {
                if (sMapHeader.teamInfo[i] == team)
                    InfoFlags[flag] |= 1 << i;
            }
        }
    }

    DC_ADDRESS(0x01fefc, 0x44)
    DC_LOC(933, 7)
    bool GetInfoFlag(const enum GlobalInfoFlags flag, const int playerNum) const
    {
        if (playerNum >= 0 && playerNum < kNumPlayers) {
            return (InfoFlags[flag] & (1 << playerNum)) != 0;
        }
        return false;
    }
    void play_recorded_events();
    bool replay_available() const;
    int GetNumThievesGuilds(int iWhichPlayer);

private:
    bool save_recorded_events(TAbstractFile* outfile);
    bool load_recorded_events(TAbstractFile* infile, int version);
    // Rebuild ownership after loading, including shipyards hidden under
    // heroes or boats.
    void setup_shipyards();

public:
    void ViewArmy(armyGroup& group, int iarmy, const hero* this_hero,
                  const town* this_town, int x, int y,
                  bool show_dismiss, bool isQuickView);
    void Overview();

    VA(0x004317d0, 0x26)
    DC_ADDRESS(0x002eb0, 0x24)
    DC_LOC(972, 8)
    hero* GetHero(int which)
    {
        if (which == eHeroNone)
            return NULL;
        else
            return &heroPool[which];
    }

    // The current selection can be empty. SoD 0x41d420 and 0x43ff20
    // use the ID getters in both the sentinel test and the live branch.
    DC_ADDRESS(0x002ed4, 0x44)
    DC_LOC(991, 1)
    hero* GetCurrHero()
    {
        return GetCurrHeroId() != eHeroNone ? &heroPool[GetCurrHeroId()] : NULL;
    }

    DC_ADDRESS(0x002f18, 0xc)
    DC_LOC(992, 1)
    int GetCurrHeroId()
    {
        return gpCurPlayer->currHero;
    }

    VA(0x0042ba30, 0x24)
    DC_ADDRESS(0x002f24, 0x28)
    DC_LOC(1016, 3)
    town* GetTown(int which)
    {
        if (which == -1)
            return NULL;
        return &townPool[which];
    }

    // Callers of the const overload must supply a valid town ID.
    DC_ADDRESS(0x169c60, 0x1c)
    DC_LOC(1022, 1)
    const town* GetTown(int which) const { return &townPool[which]; }

    DC_ADDRESS(0x01ff40, 0x58)
    DC_LOC(1023, 1)
    town* GetCurrTown()
    {
        return GetCurrTownId() != NO_TOWN_ID ? &townPool[GetCurrTownId()] : NULL;
    }

    DC_ADDRESS(0x01ff98, 0x14)
    DC_LOC(1024, 1)
    int GetCurrTownId() { return gpCurPlayer->currTown; }
    bool TownAlreadyBuiltOn(int id) const;

    DC_ADDRESS(0x169c7c, 0x1c)
    DC_LOC(1027, 1)
    const char* GetTownName(int iTownId) const
    {
        return GetTown(iTownId)->cName.c_str();
    }

    DC_ADDRESS(0x09ca84, 0x1c)
    DC_LOC(1036, 1)
    mine* GetMine(int which) { return &minePool[which]; }

    DC_ADDRESS(0x01ffac, 0x30)
    DC_LOC(1056, 1)
    garrison* GetGarrison(int which) { return &garrisonPool[which]; }

    DC_ADDRESS(0x01ffdc, 0x30)
    DC_LOC(1070, 1)
    boat* GetBoat(int which)
    {
        return &boatPool[which];
    }

    // Monoliths use one list per color. A two-way entrance is also an
    // exit. One-way entrances draw only from the matching exit list.
    // All whirlpools share a single list.

private:
    std::vector<type_point> two_way_liths[MONOLITH_POOL_COUNT];  // +0x4e67c
    std::vector<type_point> lith_exits[MONOLITH_POOL_COUNT];  // +0x4e6fc

    std::vector<type_point> whirlpools;  // +0x4e77c
    // Each gate's map cell holds its index in scan order.
    std::vector<type_point> underground_gates;  // +0x4e78c

    // The two vectors share indices. A pair points both ways, while a
    // gate with no available partner keeps -1.
    //
    // index                     0        1        2
    // underground_gates       gate A   gate B   gate C
    // underground_gate_exits     2       -1        0
    //                           A <--------------> C
    std::vector<long> underground_gate_exits;  // +0x4e79c
    std::vector<type_event_record*> recorded_events;

public:
    std::vector<type_monster_link> m_monsterLinks;

    inline const std::vector<type_point>& get_liths(long color) const;
    inline const std::vector<type_point>& get_lith_exits(long color) const;
    inline const std::vector<type_point>& get_whirlpools() const;

    void NextPlayer();

    DC_ADDRESS(0x002f4c, 0x1c)
    DC_LOC(1197, 1)
    int GetNumMapLevels() { return worldMap.GetNumLevels(); }
    void ShowScenInfo();
    NewmapCell* get_cell(type_point point);
    void GetLossConditionText(char* rText);
    void GetVictoryConditionText(char* rText);
    int GetSideDesc(char* rText, int iStartPos, int iEndPos);
};

// ConvertObject picks the replacement sprite by resource ID or town type.
//
// Evidence: Android retains all five symbols, including the three separate
// tables for villages, forts and Capitols. Windows adds the Conflux entries.
extern const char* gResourceSpriteFilenames[NUM_RESOURCES];
extern const char* gArtifactSpritePrefix;
extern const char* gTownSpriteNames[kNumTownTypes];
extern const char* gCastleSpriteNames[kNumTownTypes];
extern const char* gCapitolSpriteNames[kNumTownTypes];
// LoadRemote preserves the current week and month events across a reload.
// The week values follow PerWeek and DoNewTurn. Their names are inferred.
enum type_week_type {
    weekTypeInvalid = -1,
    weekTypeNormal = 0,
    weekTypeCreature = 1,
    weekTypeInfernoGrail = 2
};
extern type_week_type giWeekType;
extern int giWeekTypeExtra;
extern int giMonthType;
extern int giMonthTypeExtra;
// Campaign saves carry the H3SVC signature. The scenario browser
// tracks its own campaign selection separately.
//
// Evidence: This declaration and giWeekType collide in VC6's ordering of
// global.obj. Their current order places gbInCampaign first at 0x69774c.
extern bool gbInCampaign;
// Live map dimensions in tiles, initially a medium map (72 by 72).
extern int MAP_WIDTH;
extern int MAP_HEIGHT;
// start_map's seven-resource rows, indexed by setup.difficulty.
extern int gInitResourcesHuman[][NUM_RESOURCES];
extern int gInitResourcesComputer[][NUM_RESOURCES];
// start_map resolves random bonuses before recording the final choices.
extern int ArtifactGoldResource[kNumPlayers];
// SetupFirstPlayer hands the first human turn to this player.
extern int g_playerTurn;
// NextPlayer checks for a dropped connection when turn transfer fails.
extern bool gbPlayerDrop;
// Hiring uses gHeroGoldCost. Surrender budgets for rehiring at the
// original tavern price even if the global price has changed.
#define DEFAULT_HERO_GOLD_COST 2500
extern int gHeroGoldCost;
extern int iWhichPlayerFoundGrail;
// Set on a normal victory and cleared by SetupOrigData.
extern bool bDefeatedAllPlayers;
// A reserved hero overrides GetStartingHeroId for this player once.
// readHeroData clears that slot as soon as it consumes the ID.
extern THeroID playerHeroFaces[kNumPlayers];
// The hourglass advances as the computer processes its heroes.
extern int iCurHourGlassPhase;
// Reset at the start of the computer's turn. No surviving reader is known.
extern int iSandAnim;
// giCurPlayerBit marks the acting player. giCurWatchPlayerBit marks
// the local viewer, who may be watching somebody else's turn.
extern unsigned char giCurPlayerBit;
void AI_examine_map();
// Suppress interactive notifications until scenario setup finishes.
extern int gbInNewGameSetup;

// The player whose turn it is. In hotseat, GetLocalPlayerGamePos falls
// back to the last human during computer turns.
DATA(0x0069cca8)
extern int giCurPlayer;

void StartAITheme();
// Local player position for all other protocols.
extern int giThisGamePos;

void DebugOut(char* format, ...);
bool InitializeRandomTavernText();
void ComputeUALoc(int whichPlayer);

// Accept a player number and check the whole team for a human ally.
DC_ADDRESS(0x037fd8, 0x28)
DC_LOC(1370, 2)
inline bool game::is_human_ally(int player_number) const
{
    return IsHumanTeam(GetTeam(player_number));
}

// In Restoration of Erathia the four original elementals are neutral.
VA(0x004c6690, 0x43)
inline TTownType game::get_creature_alignment(TCreatureType creature) const
{
    if (iGameType == GAME_TYPE_ROE && isBaseElemental(creature))
        return eTownNeutral;
    return akCreatureTypeTraits[creature].townType;
}

DC_ADDRESS(0x02000c, 0x58)
DC_LOC(1375, 3)
inline TTownType game::get_alignment(int player_id) const
{
    return player_id >= 0
        ? sSetup.alignment[player_id] : eTownNeutral;
}

VA(0x0042ed80, 0x4D)
DC_ADDRESS(0x038000, 0x3c)
DC_LOC(1380, 2)
inline NewmapCell* game::get_cell(type_point point)
{
    return worldMap.cell(point.x, point.y, point.z);
}

// One-based turn number. Each month lasts four seven-day weeks.
DC_ADDRESS(0x0bd05c, 0x44)
DC_LOC(1390, 3)
inline short game::get_current_turn() const
{
    return day + (week - 1) * DAYS_PER_WEEK + (month - 1) * DAYS_PER_MONTH;
}

DC_ADDRESS(0x12ca94, 0x14)
DC_LOC(1395, 2)
inline const std::vector<type_point>& game::get_liths(long color) const
{
    return two_way_liths[color];
}

DC_ADDRESS(0x12caa8, 0x14)
DC_LOC(1400, 2)
inline const std::vector<type_point>& game::get_lith_exits(long color) const
{
    return lith_exits[color];
}

DC_ADDRESS(0x12cabc, 0xc)
DC_LOC(1405, 2)
inline const std::vector<type_point>& game::get_whirlpools() const
{
    return whirlpools;
}

DC_ADDRESS(0x03803c, 0x28)
DC_LOC(1410, 2)
inline bool game::TownAlreadyBuiltOn(int id) const
{
    return townPool[id].builtThisTurn != 0;
}

// The adventure and combat handlers compare the encoded cheat text.
// Dreamcast type 0x3dc2 declares the default constructor and GetCode,
// but no body or active caller is known for either.
class TCheatCode {
public:
    TCheatCode();

    DC_ADDRESS(0x002f68, 0x1c)
    DC_LOC(1423, 4)
    TCheatCode(const char* _code) { encode(_code); }

    DC_ADDRESS(0x002f84, 0x1c)
    DC_LOC(1429, 2)
    bool compare(const char* arg) const
    {
        return stricmp(code, arg) == 0;
    }
    const char* GetCode() const;

private:
    void encode(const char* _code);
    static const char* a;
    static const char* b;
    char code[200];
};
SIZE(TCheatCode, 200);

// Substitute letters and preserve other characters. Leave room for the
// terminator even if the input fills the entire array.
//
// Evidence: SoD 0x41d580 calls the int overload of min at 0x41d650.
// The cast disambiguates it from the double overload.
VA(0x00402a30, 0xA1)
DC_ADDRESS(0x002fa0, 0x88)
MAC_ADDRESS(0x000958, 0xdc)
DC_LOC(1439, 14)
inline void TCheatCode::encode(const char* _code)
{
    int i;
    for (i = 0; i < min(static_cast<int>(strlen(_code)), sizeof code - 1); i++) {
        if (isalpha(_code[i]))
            code[i] = b[tolower(_code[i]) - 'a'];
        else
            code[i] = _code[i];
    }
    code[i] = 0;
}

#endif  /* HOMM3_GAME_H */
