#ifndef HOMM3_GAME_H
#define HOMM3_GAME_H

#include "keycolor.h"
#include "playercount.h"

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
#include "DC_precompiledheaders.h"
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

// Each random dwelling takes a faction and a level from these sources.
//
// Map object     Faction                         Level range
// 216            linked town or map mask         from map
// 217            linked town or map mask         both ends = object subtype
// 218            only the subtype's faction      from map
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

class town;

// The map can override a hero's defaults. Each bCustom flag controls
// the corresponding group independently.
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
    long turnProductionResource[NUM_RESOURCES];
    double resource_value[NUM_RESOURCES];
    int average_resource_value;
    float turnValueOfAvgArtifact;
};

// Each player has a list of active hero IDs and two tavern offers.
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
    THeroID currHero;  // eHeroNone when no hero is selected.
    THeroID heroes[HERO_SLOT_COUNT];
    // Shared by all the player's taverns.
    THeroID recruits[TAVERN_RECRUIT_COUNT];
    unsigned char startingNumHeroes;
    int personality;
    signed char extraPuzzlePieces;
    type_point puzzle_guess;
    signed char iDeathCountDown;
    signed char numTowns;
    signed char currTown;  // -1 when no town is selected.
    signed char towns[TOWN_SLOT_COUNT];
    unsigned char placement_help_enabled;
    std::vector<type_point> shipyards;
    long resources[NUM_RESOURCES];
    unsigned long MysticalGardenFlags;
    unsigned long MagicSpringFlags;
    unsigned long DeadGuyFlags;
    unsigned long LeanToFlags;
    unsigned long dpid;
    // SetName copies at most twenty bytes, leaving the last byte untouched.
    char cName[kMaxPlayerNameLength + 1];
    bool isLocal;
    bool isHuman;
    int quickCombat;
    // Each combination is offered only once. The game sets its bit before
    // prompting, so a refusal also prevents a second offer.
    std::bitset<kNumCombinationArtifacts> m_offeredCombinations;

    playerData();
    AI ai;
    int load(TAbstractFile* infile, int saveVersion);
    bool IsHuman() const;
    int save(TAbstractFile* outfile);
    bool add_garrison_hero(town* our_town);
    bool HasMobileHero();
    THeroID NextHero();
    int NextTown();
    int NumOfGivenArtifact(TArtifact iWhichArtifact) const;
    int FindHero(THeroID id) const;
    int FindTown(int id) const;
    int BuildingsOwned(TTownType townType, int buildingId, int mageLevel);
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
        unsigned char CanBeHuman;
        unsigned char CanBeComputer;
        int AIStrategy;
        // One allowed-town bit per faction, including Conflux.
        unsigned short legal_alignments;
        unsigned char HasRandomAlignment;
        unsigned char GenerateHero;
        // The map supplies a location only for players with a main town.
        // On Restoration of Erathia maps the town type stays eTownNeutral.
        bool m_hasMainTown;
        TTownType m_mainTownType;
        type_point CastleLoc;
        signed char hasRandomHero;
        THeroID nonRandomHeroId;
        THeroID nonRandomHeroCustomPortrait;
        char nonRandomHeroCustomName[kMaxHeroNameLength];
        int m_numPlaceholders;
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
        void read(TAbstractFile* infile, int mapVersion);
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
    int Size;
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
    TTownType townType;
    char bIsGrouped;
    // The first mask forbids spells in the guild. The second requires them.
    std::bitset<kNumSpells> SpellDisabledMask;
    std::bitset<kNumSpells> m_fixedSpells;
};

// A dwelling holds up to four creature types and one shared guard army.
class generator {
public:
    signed char genClass;
    signed char genType;
    TCreatureType type[GENERATOR_CREATURE_SLOTS];
    // Each creature type has a separate population.
    short population[GENERATOR_CREATURE_SLOTS];
    armyGroup guards;
    unsigned char mapX;
    unsigned char mapY;
    unsigned char mapZ;

    generator();
    void Initialize(long new_owner);

    inline long get_owner() const { return playerOwner; }
    bool load(TAbstractFile* infile);
    void remove_bonus();
    bool save(TAbstractFile* outfile);
    void set_owner(long owner);
    void update_bonus();

protected:
    signed char playerOwner;
    signed char town_id;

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
    signed char playerOwner;
    signed char type;
    // start_map gives abandoned mines their guards.
    unsigned char is_abandoned;
    armyGroup m_guards;
    unsigned char mapX;
    unsigned char mapY;
    unsigned char mapZ;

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
    signed char color[kNumPlayers];
    signed char handicap[kNumPlayers];
    TTownType alignment[kNumPlayers];
    signed char playerPos[kNumPlayers];
    signed char difficulty;
    // NewSMapHeader::Get receives the directory and filename separately.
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
    int version;
    type_game_type m_gameType;
    NewSMapHeader m_mapHeader;
    SGameSetupOptions m_mapSetup;
    // This flag takes one byte in memory and two in the file.
    bool m_campaignGame;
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

// UpdateGameVars uses both tables to restore the player slots.
inline const char* t_save_game_header::get_player_dead() const { return m_playerDead; }
inline const int* t_save_game_header::get_was_human() const { return m_wasHuman; }

inline int t_save_game_header::get_version() const { return version; }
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
    unsigned char hasText;
    std::string signText;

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
    signed char playerOwner;
    armyGroup garrisonArmy;
    // A computer hero checks this flag before taking troops.
    unsigned char m_removableTroops;
    unsigned char mapX;
    unsigned char mapY;
    unsigned char mapZ;
};

// A quest identifies its monster by the number in the map file.
// add_monster pairs that number with the monster's map position.
struct type_monster_link {
    int m_identifier;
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
        std::string RumourText;
        unsigned char Unavailable;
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
    short difficultyRating;
    t_campaign_state sCampaign;
    signed char bNewCampaignStarted;
    // Transfers, autosaves and player-exit saves leave this name unchanged.
    // Loading a game restores it from the saved header.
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
    signed char heroAllocInfo[kNumHeroes];
    // One bit per player position eligible to receive this hero.
    std::bitset<kNumPlayers> m_heroPoolMap[kNumHeroes];
    // The random pool tracks both previous draws and permanent exclusions.
    // GetRandomArtifactId resets exhausted classes from reservedArtifactInfo,
    // keeping the current exclusions out of the draw.
    bool artifactAllocInfo[kNumArtifacts];
    bool reservedArtifactInfo[kNumArtifacts];

private:
    unsigned char InfoFlags[MaxInfoFlags];

public:
    unsigned char GuardFlags[KEY_COLOR_COUNT];
    unsigned short cartographerMask[3];
    unsigned char cartographerFlags[3];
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
    THeroID GetHeroId(type_point hero_location);
    int HeroIDToHeroPos(playerData* pPlayer, THeroID id);
    int TownIDToTownPos(playerData* pPlayer, int id);
    boat* GetHeroBoat(THeroID id, bool occupied);
    int GetTownId(int x, int y, int z);
    int GetMineId(int x, int y, int z);
    int MineTypesOwned(int iWhichPlayer, int iMineType);
    int GetGeneratorId(int x, int y, int z);
    int GetGarrisonId(int x, int y, int z);
    int GetBoatsBuilt();
    void SetRandomHeroArmies(THeroID iHero, bool bCheat,
                             bool minimal);
    int GetRandomNumTroops(TCreatureType whichMon);
    TArtifact GetRandomArtifactId(int ArtifactClass);
    // With countOnly clear the game also rerolls puzzlePiecesRemoved.
    int SetupPuzzlePieces(int whichPlayer, int countOnly);
    void GiveArmy(armyGroup* thisMonInfo, TCreatureType iMonType,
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
    // Saved games are in GAMES, or in the folder of it given (relative to
    // GAMES, "" or NULL for GAMES itself); network transfers are in DATA.
    int LoadGame(const char* filename, int bIsOrigData, int bIsQuickLoad,
                 const char* folder = NULL);
    bool SaveGame(const char* filename, bool bDetermineSuffix,
                  bool bCampaignWinMode, bool compressIt, bool xferFile,
                  const char* folder = NULL);
    // The HD edition's daily saves: keep a copy of the autosave just made
    // under the date (Misc.TournamentSaver).
    void KeepAutosaveOfTheDay(const char* autosaveName);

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
    void record_move(hero* current_hero, EMapDirection direction,
                     type_point destination);
    void record_player_death(char player_id);
    void record_teleport(hero* current_hero, type_point destination);
    void ShowLuckInfo(hero* thisHero, int iMBType);
    void ShowMoraleInfo(hero* thisHero, int iMBType);
    void record_hide_hero(hero* current_hero, char old_owner, bool townGarrison);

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

    bool IsLocalHumanTeam(int teamNum) const;
    bool IsLivingTeam(int teamNum) const;

    // One human player makes the entire team human.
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
    inline bool IsComputerTeam(int teamNum) const
    {
        if (teamNum < 0)
            return false;
        return !IsHumanTeam(teamNum);
    }

    // Preserve negative player numbers as team sentinels.
    int GetTeam(int playerNum) const
    {
        if (playerNum < 0) {
            return playerNum;
        } else {
            return sMapHeader.teamInfo[playerNum];
        }
    }

    // Return the player bits for everyone on this team, including playerNum.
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

    bool GetInfoFlag(const enum GlobalInfoFlags flag, const int playerNum) const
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
    bool replay_available() const;
    int GetNumThievesGuilds(int iWhichPlayer);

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
    bool load_recorded_events(TAbstractFile* infile, int version);
    // Rebuild ownership after loading, including shipyards hidden under
    // heroes or boats.
    void setup_shipyards();

public:
    void ViewArmy(armyGroup& group, int iarmy, const hero* this_hero,
                  const town* this_town, int x, int y,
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

    town* GetTown(int which)
    {
        if (which == -1)
            return NULL;
        return &townPool[which];
    }

    // Callers of the const overload must supply a valid town ID.
    const town* GetTown(int which) const { return &townPool[which]; }

    town* GetCurrTown()
    {
        return GetCurrTownId() != NO_TOWN_ID ? &townPool[GetCurrTownId()] : NULL;
    }

    int GetCurrTownId() { return gpCurPlayer->currTown; }
    bool TownAlreadyBuiltOn(int id) const;

    const char* GetTownName(int iTownId) const
    {
        return GetTown(iTownId)->cName.c_str();
    }

    mine* GetMine(int which) { return &minePool[which]; }

    garrison* GetGarrison(int which) { return &garrisonPool[which]; }

    boat* GetBoat(int which)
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
    std::vector<long> underground_gate_exits;
    std::vector<type_event_record*> recorded_events;

public:
    std::vector<type_monster_link> m_monsterLinks;

    inline const std::vector<type_point>& get_liths(long color) const;
    inline const std::vector<type_point>& get_lith_exits(long color) const;
    inline const std::vector<type_point>& get_whirlpools() const;

    void NextPlayer();

    int GetNumMapLevels() { return worldMap.GetNumLevels(); }
    void ShowScenInfo();
    NewmapCell* get_cell(type_point point);
    void GetLossConditionText(char* rText);
    void GetVictoryConditionText(char* rText);
    int GetSideDesc(char* rText, int iStartPos, int iEndPos);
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
extern int giWeekTypeExtra;
extern int giMonthType;
extern int giMonthTypeExtra;
// Campaign saves carry the H3SVC signature. The scenario browser
// tracks its own campaign selection separately.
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
extern int giCurPlayer;

void StartAITheme();
// Local player position for all other protocols.
extern int giThisGamePos;

void DebugOut(char* format, ...);
bool InitializeRandomTavernText();
void ComputeUALoc(int whichPlayer);

// Accept a player number and check the whole team for a human ally.
inline bool game::is_human_ally(int player_number) const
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

inline TTownType game::get_alignment(int player_id) const
{
    return player_id >= 0
        ? sSetup.alignment[player_id] : eTownNeutral;
}

inline NewmapCell* game::get_cell(type_point point)
{
    return worldMap.cell(point.x, point.y, point.z);
}

// One-based turn number. Each month lasts four seven-day weeks.
inline short game::get_current_turn() const
{
    return day + (week - 1) * DAYS_PER_WEEK + (month - 1) * DAYS_PER_MONTH;
}

inline const std::vector<type_point>& game::get_liths(long color) const
{
    return two_way_liths[color];
}

inline const std::vector<type_point>& game::get_lith_exits(long color) const
{
    return lith_exits[color];
}

inline const std::vector<type_point>& game::get_whirlpools() const
{
    return whirlpools;
}

inline bool game::TownAlreadyBuiltOn(int id) const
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
        return stricmp(code, arg) == 0;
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
    int i;
    for (i = 0; i < min(static_cast<int>(strlen(_code)), sizeof code - 1); i++) {
        if (isalpha(_code[i]))
            code[i] = b[tolower(_code[i]) - 'a'];
        else
            code[i] = _code[i];
    }
    code[i] = 0;
}

#endif
