#ifndef HOMM3_GAME_H
#define HOMM3_GAME_H

#include "fixed_ints.h"
#include "keycolor.h"
#include "playercount.h"

#include <ctype.h>
#include <limits.h>
#include <map>
#include <string.h>
#include <vector>

#include "advmgr_objects.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "creaturetype_fwd.h"
#include "difficulty.h"
#include "hero.h"
#include "DC_precompiledheaders.h"
#include "mapcell.h"
#include "maptext.h"
#include "savegame.h"
#include "secondaryskill.h"
#include "smackmgr.h"
#include "struct.h"
#include "text_compare.h"
#include "town.h"
#include "victorylossconditions.h"

namespace Era {
bool running();
// The upgrades as the scripts have changed them.
i32 upgradeOf(i32 unit, i32 original);
bool upgradable(i32 unit, bool original);
}

// Capturing an object and rebuilding the visibility map use the same radii.
#define FLAGGED_OBJECT_VISIBILITY_RADIUS 3
#define TOWN_VISIBILITY_RADIUS 5
#define WATCHTOWER_VISIBILITY_RADIUS 20
#define COVER_OF_DARKNESS_RADIUS 20
#define OBSERVATORY_VISIBILITY_RADIUS 20  // Also the Pillar of Fire.

// Pyramids offer a spell from this level. The AI values the same pool.
const i32 PYRAMID_SPELL_LEVEL = 5;

// Rows in RANDTVRN.TXT and matching flags in the save.
const i32 RANDOM_TAVERN_RUMOUR_COUNT = 256;
extern const char* cRandomTavernText[RANDOM_TAVERN_RUMOUR_COUNT];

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

const i32 DAYS_PER_WEEK = DAY_OF_WEEK_SUNDAY;
const i32 WEEKS_PER_MONTH = 4;
const i32 DAYS_PER_MONTH = DAYS_PER_WEEK * WEEKS_PER_MONTH;

THeroID read_hero_id(TAbstractFile* infile, i32 mapVersion);
THeroID load_hero_id(TAbstractFile* infile, i32 saveVersion);

class CObjectType;
class CObject;
class type_event_record;
class MonsterData;

// A campaign placeholder can request a particular hero. The others take
// remaining heroes in descending order of the placeholder's power rating.
struct t_hero_placeholder {
public:
    // read_hero_placeholder converts this map byte to eHeroNone.
    enum { HERO_ID_BY_POWER_RATING = 0xff };
    CObject* m_object;
    i8 m_owner;
    THeroID m_heroId;
    // Retail bug: Named placeholders leave this byte uninitialized, yet
    // convert_placeholders sorts the whole list by it before matching IDs.
    i8 m_powerRating;
};

// Each random dwelling takes a faction and a level from these sources.
//
// Map object     Faction                         Level range
// 216            linked town or map mask         from map
// 217            linked town or map mask         both ends = object subtype
// 218            only the subtype's faction      from map
struct type_random_generator {
public:
    // The mask is present only when the town identifier is zero.
    i32 m_linkedTownIdentifier;
    i16 m_factionMask;
    i8 m_owner;
    i8 m_minLevel;
    i8 m_maxLevel;
    CObject* m_object;
};

class town;

// The map can override a hero's defaults. Each bCustom flag controls
// the corresponding group independently.
struct HeroExtra {
    char Owner;
    THeroID id;
    i32 m_mapIdentifier;
    bool bCustomName;
    char Name[kMaxHeroNameLength + 1];
    bool m_customExperience;
    i32 Experience;
    bool bCustomPortraitNumber;
    u8 PortraitNumber;
    bool bCustomSecondarySkills;
    i32 NumSecondarySkills;
    char secondarySkill[kNumSecSkillsPerHero];
    char secondarySkillLevel[kNumSecSkillsPerHero];
    bool bCustomArmies;
    TCreatureType armies[armyGroup::ARMY_GROUP_SLOT_COUNT];
    i16 numTroops[armyGroup::ARMY_GROUP_SLOT_COUNT];
    char GroupFormation;  // Read from the map but unused here.
    bool bCustomArtifacts;
    type_artifact artifacts[kNumArtifactSlots];
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    u8 numInBackpack;
    type_point location;
    char PatrolRadius;  // A negative radius disables patrolling.
    bool m_hasCustomBiography;
    MapText m_biography;
    // -1 keeps the default sex for this hero.
    i32 m_sex;
    bool m_customSpells;
    std::bitset<kNumSpells> m_spells;
    bool m_customPrimarySkills;
    u8 m_primarySkills[kNumPrimarySkills];

    void initialize(THeroID heroId);
    bool readMapSkills(TAbstractFile* file);
    bool readMapArtifacts(TAbstractFile* file, i32 version);
};

struct type_university {
    TSecondarySkill skills[UNIVERSITY_SKILL_COUNT];
};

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
struct AI {
public:
    float gameAttentionValue[3];
    float turnAttentionValue[3];
    i32 turnProductionResource[NUM_RESOURCES];
    double resource_value[NUM_RESOURCES];
    i32 average_resource_value;
    float turnValueOfAvgArtifact;
};

// Each player has a list of active hero IDs and two tavern offers.
class playerData {
public:
    // The tavern refuses to hire another hero once this list fills.
    enum {
        HERO_SLOT_COUNT = kMaxHeroesPerPlayer,
        TAVERN_RECRUIT_COUNT = 2,
        FIRST_RECRUIT = 0,
        SECOND_RECRUIT = 1,
        // Number of town IDs stored per player in a save.
        TOWN_SLOT_COUNT = 72
    };
    i8 color;
    i8 numHeroes;
    THeroID currHero;  // eHeroNone when no hero is selected.
    THeroID heroes[HERO_SLOT_COUNT];
    // Shared by all the player's taverns.
    THeroID recruits[TAVERN_RECRUIT_COUNT];
    u8 startingNumHeroes;
    i32 personality;
    i8 extraPuzzlePieces;
    type_point puzzle_guess;
    i8 iDeathCountDown;
    i8 numTowns;
    i8 currTown;           // -1 when no town is selected.
    i8 towns[TOWN_SLOT_COUNT];
    u8 placement_help_enabled;
    std::vector<type_point> shipyards;
    i32 resources[NUM_RESOURCES];
    u32 MysticalGardenFlags;
    u32 MagicSpringFlags;
    u32 DeadGuyFlags;
    u32 LeanToFlags;
    u32 dpid;
    // SetName copies at most twenty bytes, leaving the last byte untouched.
    char cName[kMaxPlayerNameLength + 1];
    bool isLocal;
    bool isHuman;
    i32 quickCombat;
    // Each combination is offered only once. The game sets its bit before
    // prompting, so a refusal also prevents a second offer.
    std::bitset<kNumCombinationArtifacts> m_offeredCombinations;

    playerData();
    AI ai;
    i32 load(TAbstractFile* infile, i32 saveVersion);
    bool IsHuman() const;
    i32 save(TAbstractFile* outfile);
    bool add_garrison_hero(town* our_town);
    bool HasMobileHero();
    THeroID NextHero();
    i32 NextTown();
    i32 NumOfGivenArtifact(TArtifact iWhichArtifact) const;
    i32 FindHero(THeroID id) const;
    i32 FindTown(i32 id) const;
    i32 BuildingsOwned(TTownType townType, i32 buildingId, i32 mageLevel);
    bool IsLocalHuman() const;
    const char* GetName();
    // The name on the screen, in the selected language where the game gave it.
    const char* get_shown_name() const;
    bool has_typed_name() const;
    bool has_color_name() const;
    void SetName(char* cNewName);
    void AssignNetInfo(CNetPlayerInfo* pNetPlayerInfo);
    void GetNetInfo(CNetPlayerInfo* pNetPlayerInfo);
    void ClearNetInfo();
    // A player can have only one Capitol across all towns.
    bool HasCapitol();
    void Init();
    bool hasGivenArtifact(TArtifact artifact);
    void guess_grail_location(i32 player_id);
};

// A player slot pairs a hero ID with a custom name. The map byte 0xff
// becomes eHeroNone. Portrait overrides are stored separately.
struct t_hero_identity {
public:
    THeroID m_heroId;
    std::string m_name;
};

// Shared by the scenario list, the loaded map and the saved-game header.
class CMapHeaderData {
public:
    class TPlayerSlotAttributes {
    public:
        u8 CanBeHuman;
        u8 CanBeComputer;
        i32 AIStrategy;
        // One allowed-town bit per faction, including Conflux.
        u16 legal_alignments;
        u8 HasRandomAlignment;
        u8 GenerateHero;
        // The map supplies a location only for players with a main town.
        // On Restoration of Erathia maps the town type stays eTownNeutral.
        bool m_hasMainTown;
        TTownType m_mainTownType;
        type_point CastleLoc;
        i8 hasRandomHero;
        THeroID nonRandomHeroId;
        THeroID nonRandomHeroCustomPortrait;
        char nonRandomHeroCustomName[kMaxHeroNameLength];
        i32 m_numPlaceholders;
        std::vector<t_hero_identity> m_heroes;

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
        void read(TAbstractFile* infile, i32 mapVersion);
    };

    // The map key supplies the hero ID.
    class t_hero_customization {
    public:
        THeroID m_portrait;
        std::string m_name;
        std::bitset<kNumPlayers> m_players;
        t_hero_customization(THeroID portrait, std::string name,
                             std::bitset<kNumPlayers> availability)
            : m_portrait(portrait), m_name(name), m_players(availability)
        {
        }
    };

    i32 iVersion;
    u8 IsPlayable;
    u8 iDifficulty;
    u8 numPlayers;
    u8 minNumHumanPlayers;
    u8 maxNumHumanPlayers;
    u8 lastTownNameAssigned;
    u8 mapHasNotBeenSaved;
    u8 m_maxHeroLevel;
    char numTeams;
    char teamInfo[kNumPlayers];
    i32 Size;
    bool HasTwoLayers;
    std::vector<THeroID> m_placeholders;
    VictoryConditionStruct m_victoryCondition;
    LossConditionStruct m_lossCondition;
    TPlayerSlotAttributes PlayerSlotAttributes[kNumPlayers];
    // The base header owns this map.
    std::map<THeroID, t_hero_customization> m_heroPlayerSetups;
};

class NewSMapHeader : public CMapHeaderData {
public:
    MapText Name;
    MapText Description;
    std::bitset<kNumHeroes> m_availableHeroes;
    i32 Get(const char* directory, const char* filename, i32 campaignMap);
    i32 Read(TAbstractFile* infile, i32 campaignMap);
    i32 Save(TAbstractFile* outfile);
    i32 Load(TAbstractFile* infile, i32 saveVersion);
    // Map strings carry a four-byte length. Saved strings use two bytes.
    static i32 readString(TAbstractFile* infile, std::string& s);
    static i32 readString(TAbstractFile* infile, MapText& text);
    i32 readVictoryCondition(char type, TAbstractFile* infile);
    i32 readLossCondition(char type, TAbstractFile* infile);
    i32 saveVictoryCondition(char type, TAbstractFile* outfile);
    // Saves older than version 25 need their campaign hero IDs remapped.
    i32 loadVictoryCondition(char type, TAbstractFile* infile,
                             i32 saveVersion);
    i32 saveLossCondition(char type, TAbstractFile* outfile);
    i32 loadLossCondition(char type, TAbstractFile* infile, i32 saveVersion);

    NewSMapHeader()
    {
        iVersion = 0;
        iDifficulty = GAME_DIFFICULTY_EASY;
        numPlayers = 0;
        minNumHumanPlayers = 0;
        maxNumHumanPlayers = 0;
        lastTownNameAssigned = 0;
        mapHasNotBeenSaved = 0;
        Name = "";
        Description = "";
    }

    // Replace the base header and both strings. The hero availability
    // mask in this derived class stays intact.
    void AssignData(CMapHeaderData* pData, char* sName, char* sDesc)
    {
        static_cast<CMapHeaderData&>(*this) = *pData;
        Name = sName;
        Description = sDesc;
    }

    void GetData(CMapHeaderData* pData, char* sName, char* sDesc);
};

// Per-town overrides read from the map.
struct TownExtra {
    TownExtra() {}
    i32 m_mapIdentifier;
    char playerOwner;
    char bCustomBuildings;
    // The map stores six bytes per mask.
    i64 BuildingBuiltMask;
    i64 BuildingDisabledMask;
    char HasFort;
    char bCustomArmies;
    armyGroup townArmy;
    char bCustomName;
    MapText cName;
    TTownType townType;
    char bIsGrouped;
    // The first mask forbids spells in the guild. The second requires them.
    std::bitset<kNumSpells> SpellDisabledMask;
    std::bitset<kNumSpells> m_fixedSpells;
};

// A dwelling holds up to four creature types and one shared guard army.
class generator {
public:
    i8 genClass;
    // The full dwelling subtype fits in the alignment space before
    // type[]. Saves retain the original one-byte field and the map cell.
    i16 genType;
    TCreatureType type[GENERATOR_CREATURE_SLOTS];
    // Each creature type has a separate population.
    i16 population[GENERATOR_CREATURE_SLOTS];
    armyGroup guards;
    u8 mapX;
    u8 mapY;
    u8 mapZ;

    generator();
    void Initialize(i32 new_owner);

    inline i32 get_owner() const { return playerOwner; }
    bool load(TAbstractFile* infile);
    void remove_bonus();
    bool save(TAbstractFile* outfile);
    void set_owner(i32 owner);
    void update_bonus();

protected:
    i8 playerOwner;
    i8 town_id;

public:
    void Grow(bool addGuards);
};

// Mines and lighthouses share one ownership list. SaveMinePool writes
// three status bytes, the guard army and the trigger coordinates.
class mine {
public:
    // Lighthouses count toward sea movement and appear in the overview.
    enum EMineType {
        MINE_TYPE_LIGHTHOUSE = 100
    };
    i8 playerOwner;
    i8 type;
    // start_map gives abandoned mines their guards.
    u8 is_abandoned;
    armyGroup m_guards;
    u8 mapX;
    u8 mapY;
    u8 mapZ;

    mine()
        : playerOwner(NO_PLAYER), type(-1), is_abandoned(0)
    {
        mapX = -1;
        mapY = -1;
        mapZ = -1;
        m_guards.Initialize();
    }
};

struct SGameSetupOptions {
    i8 color[kNumPlayers];
    i8 handicap[kNumPlayers];
    TTownType alignment[kNumPlayers];
    i8 playerPos[kNumPlayers];
    i8 difficulty;
    // NewSMapHeader::Get receives the directory and filename separately.
    char cFilename[GAME_FILENAME_SIZE];
    char m_path[GAME_DIRECTORY_SIZE];
    // -1 marks a slot that cannot switch to computer control.
    i8 canFlipFromToComputer[kNumPlayers];
    i8 curSelectedPlayer;
    i8 bThisFileInitialized;
    i8 initializationNumHumans;
    i8 turnDuration;
    THeroID startingHero[kNumPlayers];
    i8 startingBonus[kNumPlayers];
    i32 save(TAbstractFile* outfile);

    SGameSetupOptions()
    {
        for (i32 i = 0; i < kNumPlayers; ++i) {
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
    i32 load(TAbstractFile* infile, i32 saveVersion);
};

#include "gameversion.h"

// A new map can request the default product. Saved headers carry the
// resolved game type, using the editor's three product numbers.
enum type_game_type {
    GAME_TYPE_DEFAULT = -1,
    GAME_TYPE_ROE = GAME_VERSION_ROE,
    GAME_TYPE_AB = GAME_VERSION_AB,
    GAME_TYPE_SOD = GAME_VERSION_SOD
};

// A saved header contains enough information to display a game and
// restore player assignments before the world is loaded.
class t_save_game_header {
public:
    // The H3SVG or H3SVC signature occupies eight bytes before the version.
    char id[8];
    i32 version;
    type_game_type m_gameType;
    NewSMapHeader m_mapHeader;
    SGameSetupOptions m_mapSetup;
    // This flag takes one byte in memory and two in the file.
    bool m_campaignGame;
    t_campaign_state m_campaign;
    std::string m_fileName;
    i32 m_difficultyRating;
    i32 m_numDeadPlayers;
    char m_playerDead[kNumPlayers];
    i32 m_wasHuman[kNumPlayers];
    i32 m_currentPlayer;
    i32 get_version() const;
    type_game_type get_game_type() const;
    const NewSMapHeader& get_map_header() const;
    const SGameSetupOptions& get_setup() const;
    const char* get_player_dead() const;
    const i32* get_was_human() const;
    t_save_game_header();
    void reset();
    i32 save(TAbstractFile* outfile);
    i32 load(TAbstractFile* infile);
    void setup();
    TMapOfText get_map() const;

private:
    // The scenario's file. The list of saved games puts the save's own name into
    // m_mapSetup.
    std::string m_mapFile;
};

// UpdateGameVars uses both tables to restore the player slots.
inline const char* t_save_game_header::get_player_dead() const { return m_playerDead; }
inline const i32* t_save_game_header::get_was_human() const { return m_wasHuman; }

inline i32 t_save_game_header::get_version() const { return version; }
inline type_game_type t_save_game_header::get_game_type() const { return m_gameType; }
inline const NewSMapHeader& t_save_game_header::get_map_header() const { return m_mapHeader; }
inline const SGameSetupOptions& t_save_game_header::get_setup() const { return m_mapSetup; }

// Both merchants stock three treasure, three minor and one major artifact.
#define MARKET_ARTIFACT_COUNT 7
struct TBlackMarket {
public:
    TArtifact artifacts[MARKET_ARTIFACT_COUNT];
};

struct Sign {
    u8 hasText;
    MapText signText;

    Sign() : hasText(0) {}
};

enum type_action_type {
    const_initialization_action = 0,
    const_normal_action = 1,
    const_remote_action = 2,
    const_recorded_action = 3
};

// A garrison stores its owner, army and trigger square.
class garrison {
public:
    i8 playerOwner;
    armyGroup garrisonArmy;
    // A computer hero checks this flag before taking troops.
    u8 m_removableTroops;
    u8 mapX;
    u8 mapY;
    u8 mapZ;
};

// A quest identifies its monster by the number in the map file.
// add_monster pairs that number with the monster's map position.
struct type_monster_link {
    i32 m_identifier;
    type_point m_point;
};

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
        MapText RumourText;
        u8 Unavailable;
    };
    // No Windows use is known.
    heroWindow* newGameWin;
    // A draw marks a spell as allocated. When the pool runs out, only
    // spells permitted by the scenario return to it.
    bool spellAllocInfo[kNumSpells];
    bool m_spellDisabledInfo[kNumSpells];
    // Show the warning about a town that cannot build the Grail only once.
    bool bGrailAsked;
    std::vector<TownExtra> townExtraPool;
    // Map overrides indexed by hero ID, including heroes still in the pool.
    HeroExtra heroExtraPool[kNumHeroes];
    i16 difficultyRating;
    t_campaign_state sCampaign;
    i8 bNewCampaignStarted;
    // Transfers, autosaves and player-exit saves leave this name unchanged.
    // Loading a game restores it from the saved header.
    char cGameFilename[GAME_PATH_SIZE];
    i8 numPlayers;
    i8 numDeadPlayers;
    i8 playerDead[kNumPlayers];
    // Days, weeks and months all count from one.
    u16 day;
    u16 week;
    u16 month;
    char cUniqueSystemID[kNumPlayers][4];
    TArtifact marketArtifacts[MARKET_ARTIFACT_COUNT];
    // Each black market stores its index in the map cell.
    typedef std::vector<TBlackMarket> BlackMarketList;
    BlackMarketList BlackMarkets;
    i16 ultimateX;
    i16 ultimateY;
    u8 ultimateZ;
    u8 ultimateRadius;
    u8 ultimateValid;
    // start_map selects the product. A saved header restores it.
    type_game_type iGameType;

    i8 bIsCheater;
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
    i8 heroAllocInfo[kNumHeroes];
    // One bit per player position eligible to receive this hero.
    std::bitset<kNumPlayers> m_heroPoolMap[kNumHeroes];
    // The random pool tracks both previous draws and permanent exclusions.
    // GetRandomArtifactId resets exhausted classes from reservedArtifactInfo,
    // keeping the current exclusions out of the draw.
    bool artifactAllocInfo[kNumArtifacts];
    bool reservedArtifactInfo[kNumArtifacts];

    // Quests and victory conditions may request a WoG item beyond the
    // scenario's random artifact pool. Those IDs have no exclusion bit.
    void reserveArtifact(TArtifact item)
    {
        if (u32(item) < kNumArtifacts)
            reservedArtifactInfo[item] = true;
    }

private:
    u8 InfoFlags[MaxInfoFlags];

public:
    u8 GuardFlags[KEY_COLOR_COUNT];
    u16 cartographerMask[3];
    u8 cartographerFlags[3];
    std::vector<Sign> signPool;
    std::vector<mine> minePool;
    std::vector<generator> generatorPool;
    std::vector<garrison> garrisonPool;
    std::vector<boat> boatPool;
    std::vector<type_university> university_pool;
    std::vector<type_creature_bank> creature_banks;
    // SetupPuzzlePieces reads the obelisk count as a signed byte.
    char numObelisks;
    // Each obelisk records one visit bit per player.
    char obeliskPool[MAX_OBELISKS_ON_MAP];
    char cCurRumour[0x12d];
    bool rumourAllocInfo[RANDOM_TAVERN_RUMOUR_COUNT];
    typedef std::vector<TRumour> TRumourList;
    TRumourList MapRumours;
    bool m_ssDisabled[kNumSecSkills];
    heroWindow* armyWindow;
    i32 viewFrame;

    NewfullMap* GetWorldMapData();
    type_point find_monster(i32 identifier);
    THeroID GetStartingHeroId(TTownType alignment, i32 playerPos,
                          i32 mapPosition);
    i32 Scan(i8* whichList, i32 start, i32 length);
    i32 RandomScan(i8* whichList, i32 start, i32 length,
                   i8 scanValue);
    i32 get_new_boat_id();
    i32 CreateBoat(i32 x, i32 y, i32 z, i32 owner,
                   bool bIsRemoteMove, i8 type);
    THeroID GetNewHeroId(i32 playerPos, THeroClass excluded,
                        bool prefer_alignment,
                        THeroClass preferredClass);
    void rehomeCampaignHeroSetup(THeroID heroId);
    type_point get_puzzle_origin() const;
    THeroID GetHeroId(type_point hero_location);
    i32 HeroIDToHeroPos(playerData* pPlayer, THeroID id);
    i32 TownIDToTownPos(playerData* pPlayer, i32 id);
    boat* GetHeroBoat(THeroID id, bool occupied);
    i32 GetTownId(i32 x, i32 y, i32 z);
    i32 GetMineId(i32 x, i32 y, i32 z);
    i32 MineTypesOwned(i32 iWhichPlayer, i32 iMineType);
    i32 GetGeneratorId(i32 x, i32 y, i32 z);
    i32 GetGarrisonId(i32 x, i32 y, i32 z);
    i32 GetBoatsBuilt();
    void SetRandomHeroArmies(THeroID iHero, bool bCheat,
                             bool minimal);
    i32 GetRandomNumTroops(TCreatureType whichMon);
    TArtifact GetRandomArtifactId(i32 ArtifactClass);
    // With countOnly clear the game also rerolls puzzlePiecesRemoved.
    i32 SetupPuzzlePieces(i32 whichPlayer, i32 countOnly);
    void GiveArmy(armyGroup* thisMonInfo, TCreatureType iMonType,
                  i32 iMonNum, i32 slot);
    i32 ExperienceValueOfStack(const armyGroup* whichGroup,
                               const hero* whichHero);
    void SetupTowns();
    void CheckHeroConsistency();
    void InsertObject(i32 x, i32 y, i32 z, TAdventureObjectType objType,
                      i32 objectIndex, i32 extraInfo);
    void SetupNetPlayerNames();
    void SetupDynamicStuff(i32 bUpdate, i32 bForceUpdate);
    void SetupNewOverviewType(i32 iWhichType,
                              bool bUpdate);
    i32 ProcessIconSelect(i32 codeY, bool bRightMouse);
    bool IsLocalHuman(i32 gamePos) const;
    const char* GetPlayerName(i32 gamePos);
    playerData* GetLocalPlayer();
    i32 GetLocalPlayerGamePos() const;
    i32 GetGamePosFromDPID(u32 dpid) const;
    i32 GetLastHuman() const;
    bool IsLastHuman(i32 gamePos) const;
    bool IsMultiplayer() const;
    SpellID GetRandomSpell(std::bitset<MAX_SPELL_LEVEL> spellLevels);
    SpellID GetRandomSpell(const i32 spell_level);
    // Human players may have a preselected hero in this optional array.
    bool CreateTownHeroes(THeroID* startingHeroIds);
    static i32 saveString(TAbstractFile* outfile, std::string& s);
    static i32 saveString(TAbstractFile* outfile, const MapText& text);
    static i32 loadString(TAbstractFile* infile, std::string& s);
    static i32 loadString(TAbstractFile* infile, MapText& text);

private:
    i32 LoadRumours(TAbstractFile* infile);
    i32 SaveRumours(TAbstractFile* outfile);
    i32 LoadSignPool(TAbstractFile* infile, i32 saveVersion);
    i32 SaveSignPool(TAbstractFile* outfile);

public:
    bool is_human_ally(i32 player_number) const;
    TTownType get_creature_alignment(TCreatureType creature) const;
    TTownType get_alignment(i32 player_id) const;
    void ClaimShipyard(type_point location, i32 newPlayerOwner);
    void ClaimTown(i32 townId, i32 newPlayerOwner,
                   bool bIsRemoteMove,
                   bool check_end_game);
    void ClaimMine(i32 mineId, i32 newPlayerOwner,
                   type_action_type action_type);
    void ClaimGenerator(i32 generatorId, i32 newPlayerOwner);
    void ClaimGarrison(i32 garrisonId, i32 newPlayerOwner);
    void clear_event_records(char player_id);
    type_point get_underground_gate_exit(const NewmapCell* cell) const;
    // Where the hero comes out who enters a portal or whirlpool on a level.
    bool get_random_lith_exit(const NewmapCell* entrance, i32 level,
                              type_point& result) const;
private:
    bool get_random_lith(const std::vector<type_point>& points,
                                  type_point& result, i32 cell_type,
                                  i32 excluded, i32 colour, i32 level) const;
public:
    bool get_random_lith(const NewmapCell* lith, i32 level,
                                  type_point& result) const;
    bool get_random_whirlpool(i32 excluded, i32 level, type_point& result) const;
    void record_claim_mine(i32 id, i32 new_owner);

    void record_claim_town(i32 id, i32 new_owner);
    void record_erase_object(NewmapCell* cell, type_point point);
    void record_show_boat(boat* current_boat, type_point point);
    void calculate_production();
    i16 get_base_map_score() const;
    i16 get_current_turn() const;
    i16 get_map_score() const;
    void PerDay();
    void PerWeek();
    void PerMonth();
    void SetVisibility(const i32 startX, const i32 startY, const i32 z,
                       const i32 whichPlayer, i32 range,
                       bool remote_move);
    // The Cover of Darkness hides this area again.
    void ResetVisibility(i32 start_x, i32 start_y, i32 z,
                         i32 whichPlayer, i32 range);
    void ResetAllPlayerVisibility();
    void TurnOnAIMusic();
    void TurnOffAIMusic();
    void SetupAdjacentMons();
    void ShowComputerScreen();
    // Hotseat shows the turn banner before handing control to another player.
    void WaitForPlayer(char* cText, i32 iPlayer);
    i32 TransmitSaveGame(i32 iToWho, i32 thisPlayerDead,
                         bool inGame, bool makeOrig);
    i32 ReceiveSaveGame(i32 iFileSize, i32 iFullGameCRC, i32 iFromWho,
                        bool inGame, bool isDiff);
    void DoNewTurn();
    void ShowHeroesLogo();
    void SetMapSize(i32 width, i32 height);
    void CheckForTimeEvent();
    void GiveTimeEventReward(const TTimedEvent& thisEvent, const char* message);
    void CheckForTownEvent();
    void GiveTownEventReward(const TTownEvent& thisEvent);
    bool IsHuman(i32 gamePos) const;

private:
    i32 LoadMinePool(TAbstractFile* infile, i32 saveVersion);

public:
    void add_monster(i32 identifier, type_point point);

private:
    i32 LoadGarrisonPool(TAbstractFile* infile, i32 saveVersion);
    i32 LoadTownPool(TAbstractFile* infile, i32 saveVersion);
    i32 LoadPlayerData(TAbstractFile* infile, i32 saveVersion);
    i32 LoadHeroPool(TAbstractFile* infile, i32 saveVersion);

public:
    // Saved games are in GAMES, or in the folder of it given (relative to
    // GAMES, "" or NULL for GAMES itself); network transfers are in DATA.
    i32 LoadGame(const char* filename, i32 bIsOrigData, i32 bIsQuickLoad,
                 const char* folder = NULL);
    bool SaveGame(const char* filename, bool bDetermineSuffix,
                  bool bCampaignWinMode, bool compressIt, bool xferFile,
                  const char* folder = NULL);
    // The HD edition's daily saves: keep a copy of the autosave just made
    // under the date (Misc.TournamentSaver).
    void KeepAutosaveOfTheDay(const char* autosaveName);

private:
    i32 Load(TAbstractFile* infile);
    i32 LoadBlackMarkets(TAbstractFile* infile);
    i32 SaveBlackMarkets(TAbstractFile* outfile);
    i32 SaveMinePool(TAbstractFile* outfile);
    i32 SaveGarrisonPool(TAbstractFile* outfile);
    i32 LoadBoatPool(TAbstractFile* infile, i32 saveVersion);
    i32 SaveBoatPool(TAbstractFile* outfile);
    i32 LoadObeliskPool(TAbstractFile* infile);
    i32 SaveObeliskPool(TAbstractFile* outfile);
    i32 SavePlayerData(TAbstractFile* outfile);
    i32 SaveTownPool(TAbstractFile* outfile);
    i32 SaveHeroPool(TAbstractFile* outfile);

public:
    void ValidateVictoryLossConditions(bool check_map_locations);
    void GiveTroopsToNeutralTown(i32 iTownId);
    void GiveTroopsToNeutralTowns();
    void SetupOrigData();
    bool start_map(TAbstractFile& mapFile, THeroID* playerHeroFaces,
                   t_scenario* campaignContext, type_game_type gameType);
    bool NewMap(const char* mapPath, const char* mapName,
                THeroID* playerHeroFaces, type_game_type gameType);
    void SetupFirstPlayer();
    bool load_map(TAbstractFile& mapFile);
    void applyMapHeaderAvailability();
    bool readMapHeroSetups(TAbstractFile* mapFile, i32 mapVersion);

    void set_recruits();
    void RandomizeHolyGrail();
    void RandomizeEvents();
    void ProcessOnMapTowns();
    bool ProcessOnMapHeroes();
    void InitRandomArtifacts();

private:
    void match_underground_gates();
    void randomize_university(NewmapCell* cell);

    void set_weekly_recruits(i32 playerPos);

public:
    void RandomizeHeroPool();

private:
    void clear_recruits(THeroID recruits[playerData::TAVERN_RECRUIT_COUNT]);

public:
    void replace_recruit(i32 playerPos, i32 recruitSlot);
    bool GrowCoverOfDarkness();
    void initialize_new_game(i32 difficulty, i32 campaignMap,
                             NewSMapHeader* psMapHeaderDefault, TAbstractFile* infile);
    void ResetGame(i32 difficulty, i32 campaignMap, NewSMapHeader* defaultMapHeader);

private:
    i32 Save(TAbstractFile* outfile);
    void SetCannedRumour();
    void SetMapRumour();
    void SetSpecialRumour();

public:
    void clear_event_records();
    void record_show_hero(hero* current_hero, char owner, type_point location,
                          bool is_boat);
    void ProcessRandomObjects();
    TCreatureType GetRandomMonster(i32 minLevel, i32 maxLevel);
    i32 ComputeDailyGold(i32 iWhichPlayer, bool include_silo);
    void CancelComputerScreen();

    void SetupNewRumour();

    void MakeTerrainVisible(i32 whichPlayer, u16 visMask);
    // Change the map sprite after resolving a random object or losing a Capitol.
    void ConvertObject(NewmapCell* tempCell);

    void SetMarketArtifacts();
    void SetSummoningGenerators();

    void record_hide_boat(boat* current_boat, bool occupied,
                          THeroID occupyingHero);
    void record_move(hero* current_hero, EMapDirection direction,
                     type_point destination);
    void record_player_death(char player_id);
    void record_teleport(hero* current_hero, type_point destination);
    void ShowLuckInfo(hero* thisHero, i32 iMBType);
    void ShowMoraleInfo(hero* thisHero, i32 iMBType);
    void record_hide_hero(hero* current_hero, char old_owner, bool townGarrison);

    bool OnSameTeam(i32 player1, i32 player2) const
    {
        if (player1 < 0 || player2 < 0)
            return false;
        // A newly activated faction can have no alliance. It still sees
        // its own territory, independently of other unallied factions.
        i32 team = sMapHeader.teamInfo[player1];
        return team == sMapHeader.teamInfo[player2] &&
               (team >= 0 || player1 == player2 || !Era::running());
    }
    // The four original elementals have no upgrades in Restoration of Erathia.
    bool is_base_creature_type(TCreatureType creature) const
    {
        const bool elemental = iGameType == GAME_TYPE_ROE && isBaseElemental(creature);
        return Era::upgradable(creature, !elemental && ::IsBaseCreature(creature));
    }

    TCreatureType get_upgraded_creature_type(TCreatureType creature) const
    {
        const bool elemental = iGameType == GAME_TYPE_ROE && isBaseElemental(creature);
        return TCreatureType(Era::upgradeOf(creature,
            elemental ? eCreatureNone : ::UpgradedCreatureType(creature)));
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

    bool IsLocalHumanTeam(i32 teamNum) const;
    bool IsLivingTeam(i32 teamNum) const;

    // One human player makes the entire team human.
    bool IsHumanTeam(i32 teamNum) const
    {
        if (teamNum >= 0) {
            for (i32 playerPos = 0; playerPos < kNumPlayers; ++playerPos) {
                if (sMapHeader.teamInfo[playerPos] == teamNum
                    && gpGame->IsHuman(playerPos))
                    return true;
            }
        }
        return false;
    }

    // A negative team is neither human nor computer.
    inline bool IsComputerTeam(i32 teamNum) const
    {
        if (teamNum < 0)
            return false;
        return !IsHumanTeam(teamNum);
    }

    // Preserve negative player numbers as team sentinels.
    i32 GetTeam(i32 playerNum) const
    {
        if (playerNum < 0) {
            return playerNum;
        } else {
            return sMapHeader.teamInfo[playerNum];
        }
    }

    // Return the player bits for everyone on this team, including playerNum.
    u8 GetTeamMask(i32 playerNum) const
    {
        u8 mask = 0;
        if (playerNum >= 0 && playerNum < kNumPlayers) {
            for (i32 i = 0; i < kNumPlayers; ++i) {
                if (OnSameTeam(playerNum, i))
                    mask |= 1 << i;
            }
        }
        return mask;
    }

    // The player counts as an ally too.
    u8 GetNumAllies(i32 playerNum) const
    {
        u8 numAllies = 0;
        if (playerNum >= 0 && playerNum < kNumPlayers) {
            for (i32 i = 0; i < kNumPlayers; ++i) {
                if (OnSameTeam(playerNum, i))
                    ++numAllies;
            }
        }
        return numAllies;
    }

    // Credit the whole team when one member visits the object.
    void SetInfoFlag(const enum GlobalInfoFlags flag, const i32 playerNum)
    {
        if (playerNum >= 0 && playerNum < kNumPlayers) {
            for (i32 i = 0; i < kNumPlayers; ++i) {
                if (OnSameTeam(playerNum, i))
                    InfoFlags[flag] |= 1 << i;
            }
        }
    }

    bool GetInfoFlag(const enum GlobalInfoFlags flag, const i32 playerNum) const
    {
        if (playerNum >= 0 && playerNum < kNumPlayers) {
            return (InfoFlags[flag] & (1 << playerNum)) != 0;
        }
        return false;
    }
    // Replays the opponents' moves since the local player's last turn;
    // ownTurn replays the local player's own moves of this turn instead
    // (HD).
    void play_recorded_events(bool ownTurn = false);

    // Puts other flags in place and gives back the old ones.
    void ExchangeInfoFlags(u8* flags)
    {
        for (i32 i = 0; i < MaxInfoFlags; i++)
            std::swap(InfoFlags[i], flags[i]);
    }
    i32 recordedEventCount() const { return static_cast<i32>(recorded_events.size()); }
    bool replay_available() const;
    i32 GetNumThievesGuilds(i32 iWhichPlayer);

    // The HD edition's map consistency check (mapconsistency.cpp). On the
    // local player's turn it finds records that disagree (hero lists,
    // tavern offers, armies, skills, towns' garrison and visiting heroes,
    // hero and town cells), makes one agree with the other and writes a
    // line of HD3_Autofix.log for each change. Nothing during a replay.
    void RepairMapConsistency();
    // One line of that log: the check, then what was changed.
    void LogMapRepair(const char* check, const char* format, ...);

private:
    // play_recorded_events is running.
    bool m_replayingTurn;
    bool save_recorded_events(TAbstractFile* outfile);
    bool load_recorded_events(TAbstractFile* infile, i32 version);
    // Rebuild ownership after loading, including shipyards hidden under
    // heroes or boats.
    void setup_shipyards();

public:
    void ViewArmy(armyGroup& group, i32 iarmy, const hero* this_hero,
                  const town* this_town, i32 x, i32 y,
                  bool show_dismiss, bool isQuickView);
    void Overview();

    hero* GetHero(THeroID which)
    {
        if (which == eHeroNone)
            return NULL;
        else
            return &heroPool[which];
    }

    // The current selection can be empty.
    hero* GetCurrHero()
    {
        return GetHero(GetCurrHeroId());
    }

    THeroID GetCurrHeroId()
    {
        return gpCurPlayer->currHero;
    }

    town* GetTown(i32 which)
    {
        if (which == -1)
            return NULL;
        return &townPool[which];
    }

    // Callers of the const overload must supply a valid town ID.
    const town* GetTown(i32 which) const { return &townPool[which]; }

    town* GetCurrTown()
    {
        return GetCurrTownId() != NO_TOWN_ID ? &townPool[GetCurrTownId()] : NULL;
    }

    i32 GetCurrTownId() { return gpCurPlayer->currTown; }
    bool TownAlreadyBuiltOn(i32 id) const;

    const char* GetTownName(i32 iTownId) const
    {
        return GetTown(iTownId)->get_name();
    }

    mine* GetMine(i32 which) { return &minePool[which]; }

    garrison* GetGarrison(i32 which) { return &garrisonPool[which]; }

    boat* GetBoat(i32 which)
    {
        return &boatPool[which];
    }

    // Monoliths use one list per color. A two-way entrance is also an
    // exit. One-way entrances draw only from the matching exit list.
    // All whirlpools share a single list.

private:
    std::vector<type_point> two_way_liths[MONOLITH_POOL_COUNT];
    std::vector<type_point> lith_exits[MONOLITH_POOL_COUNT];

    std::vector<type_point> whirlpools;
    // Each gate's map cell holds its index in scan order.
    std::vector<type_point> underground_gates;

    // The two vectors share indices. A pair points both ways, while a
    // gate with no available partner keeps -1.
    //
    // index                     0        1        2
    // underground_gates       gate A   gate B   gate C
    // underground_gate_exits     2       -1        0
    //                           A <--------------> C
    std::vector<i32> underground_gate_exits;
    std::vector<type_event_record*> recorded_events;

public:
    std::vector<type_monster_link> m_monsterLinks;

    const std::vector<type_point>& get_liths(i32 color) const;
    inline const std::vector<type_point>& get_lith_exits(i32 color) const;
    inline const std::vector<type_point>& get_whirlpools() const;
    bool hasGates() const { return !underground_gates.empty(); }
    // For the monoliths of a map, and for one that a plugin places during a game.
    i32 addLith(i32 color, const type_point& point);
    void openUniversity(NewmapCell* cell) { randomize_university(cell); }

    void saveForTurn(bool endTurnClick);
    void NextPlayer(bool endTurnClick = false);

    i32 GetNumMapLevels() { return worldMap.GetNumLevels(); }
    void ShowScenInfo();
    NewmapCell* get_cell(type_point point);
    void GetLossConditionText(char* rText);
    void GetVictoryConditionText(char* rText);
    i32 GetSideDesc(char* rText, i32 iStartPos, i32 iEndPos);
};

// ConvertObject picks the replacement sprite by resource ID or town type.
extern const char* gResourceSpriteFilenames[NUM_RESOURCES];
extern const char* gArtifactSpritePrefix;
extern const char* gTownSpriteNames[kNumTownTypes];
extern const char* gCastleSpriteNames[kNumTownTypes];
extern const char* gCapitolSpriteNames[kNumTownTypes];
// LoadRemote preserves the current week and month events across a reload.
// The week values follow PerWeek and DoNewTurn.
enum type_week_type {
    weekTypeInvalid = -1,
    weekTypeNormal = 0,
    weekTypeCreature = 1,
    weekTypeInfernoGrail = 2
};
extern type_week_type giWeekType;
extern i32 giWeekTypeExtra;
extern i32 giMonthType;
extern i32 giMonthTypeExtra;
// Campaign saves carry the H3SVC signature. The scenario browser
// tracks its own campaign selection separately.
extern bool gbInCampaign;
// Live map dimensions in tiles, initially a medium map (72 by 72).
extern i32 MAP_WIDTH;
extern i32 MAP_HEIGHT;
// start_map's seven-resource rows, indexed by setup.difficulty.
extern i32 gInitResourcesHuman[][NUM_RESOURCES];
extern i32 gInitResourcesComputer[][NUM_RESOURCES];
// start_map resolves random bonuses before recording the final choices.
extern i32 ArtifactGoldResource[kNumPlayers];
// SetupFirstPlayer hands the first human turn to this player.
extern i32 g_playerTurn;
// NextPlayer checks for a dropped connection when turn transfer fails.
extern bool gbPlayerDrop;
// Hiring uses gHeroGoldCost. Surrender budgets for rehiring at the
// original tavern price even if the global price has changed.
#define DEFAULT_HERO_GOLD_COST 2500
extern i32 gHeroGoldCost;
extern i32 iWhichPlayerFoundGrail;
// Set on a normal victory and cleared by SetupOrigData.
extern bool bDefeatedAllPlayers;
// A reserved hero overrides GetStartingHeroId for this player once.
// readHeroData clears that slot as soon as it consumes the ID.
extern THeroID playerHeroFaces[kNumPlayers];
// The hourglass advances as the computer processes its heroes.
extern i32 iCurHourGlassPhase;
// Reset at the start of the computer's turn. No surviving reader is known.
extern i32 iSandAnim;
// giCurPlayerBit marks the acting player. giCurWatchPlayerBit marks
// the local viewer, who may be watching somebody else's turn.
extern u8 giCurPlayerBit;
void AI_examine_map();
// Suppress interactive notifications until scenario setup finishes.
extern i32 gbInNewGameSetup;

// The player whose turn it is. In hotseat, GetLocalPlayerGamePos falls
// back to the last human during computer turns.
extern i32 giCurPlayer;

void StartAITheme();
// Local player position for all other protocols.
extern i32 giThisGamePos;

void DebugOut(char* format, ...);
bool InitializeRandomTavernText();
void RandomizeTreasure(ExtraInfoUnion* cell, bool placed = false);
void ComputeUALoc(i32 whichPlayer);

// Accept a player number and check the whole team for a human ally.
inline bool game::is_human_ally(i32 player_number) const
{
    return IsHumanTeam(GetTeam(player_number));
}

// In Restoration of Erathia the four original elementals are neutral.
inline TTownType game::get_creature_alignment(TCreatureType creature) const
{
    if (iGameType == GAME_TYPE_ROE && isBaseElemental(creature))
        return eTownNeutral;
    return akCreatureTypeTraits[creature].townType;
}

inline TTownType game::get_alignment(i32 player_id) const
{
    return player_id >= 0
        ? sSetup.alignment[player_id] : eTownNeutral;
}

inline NewmapCell* game::get_cell(type_point point)
{
    return worldMap.cell(point.x, point.y, point.z);
}

// One-based turn number. Each month lasts four seven-day weeks.
inline i16 game::get_current_turn() const
{
    return day + (week - 1) * DAYS_PER_WEEK + (month - 1) * DAYS_PER_MONTH;
}

inline const std::vector<type_point>& game::get_lith_exits(i32 color) const
{
    // Only two-way monoliths gained additional colors.
    if (u32(color) >= MONOLITH_POOL_COUNT) {
        static const std::vector<type_point> noExits;
        return noExits;
    }
    return lith_exits[color];
}

inline const std::vector<type_point>& game::get_whirlpools() const
{
    return whirlpools;
}

inline bool game::TownAlreadyBuiltOn(i32 id) const
{
    return townPool[id].builtThisTurn != 0;
}

// The adventure and combat handlers compare the encoded cheat text.
class TCheatCode {
public:
    TCheatCode();

    TCheatCode(const char* _code) { encode(_code); }

    bool compare(const char* arg) const
    {
        return compareIgnoringCase(code, arg) == 0;
    }
    const char* GetCode() const;

private:
    void encode(const char* _code);
    static const char* a;
    static const char* b;
    char code[200];
};

// Substitute letters and preserve other characters. Leave room for the
// terminator even if the input fills the entire array.
inline void TCheatCode::encode(const char* _code)
{
    i32 i;
    i32 length = strlen(_code);
    if (length > static_cast<i32>(sizeof code - 1))
        length = sizeof code - 1;
    for (i = 0; i < length; i++) {
        if (isalpha(_code[i]))
            code[i] = b[tolower(_code[i]) - 'a'];
        else
            code[i] = _code[i];
    }
    code[i] = 0;
}

#endif
