#ifndef HOMM3_GAME_H
#define HOMM3_GAME_H

#include "keycolor.h"
#include "playercount.h"

#include <ctype.h>
#include <direct.h>
#include <map>
#include <memory>
#include <string.h>
#include <vector>

#include "advmgr.h"
#include "advmgr_objects.h"
#include "creature_bank.h"
#include "creaturetype.h"
#include "creaturetype_fwd.h"
#include "customcampaign.h"
#include "campaignbrief.h"
#include "hero.h"
#include "DC_precompiledheaders.h"
#include "mapcell.h"
#include "netmsg.h"
#include "savegame.h"
#include "secondaryskill.h"
#include "seerhut.h"
#include "smackmgr.h"
#include "struct.h"
#include "town.h"
#include "victorylossconditions.h"

// Both shipyards stop offering boats once this many are allocated.
enum EBoatConstructionLimit { MAX_BUILT_BOATS = 64 };

// Windows saves starting with version 32 contain all eight monolith pools.
// Earlier saves carry the three original variants.
enum EMonolithPoolCount {
    LEGACY_MONOLITH_POOL_COUNT = 3,
    MONOLITH_POOL_COUNT = 8
};

// DoEventTemple doubles its morale reward on this rung; move_hero stops a
// low-value full-hourglass move on it.
enum EDayOfWeek {
    DAY_OF_WEEK_SUNDAY = 7
};

int __fastcall readHeroId(TAbstractFile* infile, int mapVersion);
int __fastcall loadHeroId(TAbstractFile* infile, int saveVersion);

// The map record GetWorldMapData hands out. Its first 0xd0 bytes are the
// scenario's object/event vectors. The seventh and eighth vectors are exposed
// only to advmgr.cpp.
class CObjectType;
class CObject;
class type_event_record;
class MonsterData;
class CMapObjectData {
public:
    virtual ~CMapObjectData();
    virtual void getAIPaymentValue();
    virtual void isSatisfied();
    virtual void takePayment();
    virtual void doProgressDialog();
    virtual void doProposalDialog();
    virtual void getRequirementText();
    virtual void getQuestDescription();
    virtual void questType();
    virtual void notifyHeroDefeated(int heroId, int player);
    virtual void notifyMonsterDefeated(type_point point, int player);
    virtual void load();
    virtual void loadFromMap();
    virtual void save();
    virtual void setDefaultText();
};

// Two of the map-object pools readObject appends to. Both elements are
// sixteen bytes wide.

// The hero-placeholder record, from readObject's id-214 arm. The object
// pointer is stored FIRST, before the first stream read; the hero id widens
// an 0xff sentinel to -1 and only that case reads a power rating, which is
// why the rating byte can be left uninitialised.
struct HeroPlaceholderData {
public:
    // The stream's "no fixed hero" sentinel. readObject widens it to -1 in
    // the record and only that case goes on to read the power-rating byte,
    // which is why the rating can stay uninitialised on every other record.
    enum { HERO_ID_BY_POWER_RATING = 0xff };
    CObject* m_object;
    unsigned char m_owner;
    // readObject's hero-placeholder arm stores the byte owner at +4 and the
    // full hero ID at +8.
    int m_heroId;
    unsigned char m_powerRating;
};

// The random-dwelling record, shared by readObject's three id-216/217/218
// arms: 216 takes both levels off the stream, 217 forces both to the object
// type's own `extra` byte, and 218 zeroes the castle id and sets the faction
// mask to `1 << extra`.
struct RandomDwellingData {
public:
    int m_castleId;
    // SoD_transformRandomDwellings sign-extends all four values before
    // handing them to pick_alignment, Random, and generator::Initialize.
    short m_factionMask;
    signed char m_owner;
    signed char m_minLevel;
    signed char m_maxLevel;
    // The dwelling arm ends its short/byte options at +8.
    CObject* m_object;
};

class town;

#pragma pack(push, 8)
class HeroExtra {
public:
    char Owner;
    int id;
    int m_objRef;  // copied to hero::m_order
    char bCustomName;
    char Name[13];  // Complete strcpy destination
    bool m_customExperience;
    int Experience;
    char bCustomPortraitNumber;
    unsigned char PortraitNumber;
    char bCustomSecondarySkills;
    int NumSecondarySkills;  // signed, the loop bound
    char secondarySkill[kNumSecSkillsPerHero];  // movsx, so plain char
    char secondarySkillLevel[kNumSecSkillsPerHero];
    char bCustomArmies;
    TCreatureType armies[armyGroup::ARMY_GROUP_SLOT_COUNT];
    short numTroops[armyGroup::ARMY_GROUP_SLOT_COUNT];  // movsx word
    char GroupFormation;
    char bCustomArtifacts;
    type_artifact artifacts[kNumArtifactSlots + 1];
    type_artifact backpack[HERO_BACKPACK_CAPACITY];
    #pragma pack(push, 1)
    unsigned char numInBackpack;
    type_point location;  // unaligned, hence the band
    char PatrolRadius;  // sign gates the patrol XY
    // The custom BIOGRAPHY: readHeroData and readMapHeroSetups read the flag
    // and text from the map's biography slot, and hero::initialize_hero
    // copies them into the hero's biography pair (see hero::getBiography).
    bool m_hasCustomBiography;
#pragma pack(pop)
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > m_biography;
    int m_sex;
    bool m_customSpells;
    std::bitset<kNumSpells> m_spells;
    bool m_customPrimarySkills;
    signed char m_primarySkills[kNumPrimarySkills];  // class trails to 0x334

    // Implicit default constructor.
    void reset(int heroId);
};
#pragma pack(pop)

// The four secondary skills a university offers, in slot order. Complete's
// game::Load likewise passes an uninitialized fill record to opaque
// vector::resize, and RandomizeUniversity fills this local with four selected
// skills. Neither path initializes the elemental schools: that operation
// belongs to the Conflux callers.
struct type_university {
public:
    TSecondarySkill skills[4];
    type_university* initializeMagicSkills();
};

// Only a forward declaration is needed here.
class CNetPlayerInfo;

enum EMapFormatVersion {
    MAP_FORMAT_RESTORATION_OF_ERATHIA = 14,
    MAP_FORMAT_ARMAGEDDONS_BLADE = 21,
    MAP_FORMAT_SHADOW_OF_DEATH = 28
};

// The upgrade-town victory's two level domains (map-format ordinals).
// CheckForUpgradedTown maps each to the matching type_building_id bit:
// town/city/capitol halls, fort/citadel/castle.
enum EVictoryHallLevel {
    VICTORY_HALL_TOWN = 0,
    VICTORY_HALL_CITY = 1,
    VICTORY_HALL_CAPITOL = 2
};
enum EVictoryCastleLevel {
    VICTORY_CASTLE_FORT = 0,
    VICTORY_CASTLE_CITADEL = 1,
    VICTORY_CASTLE_CASTLE = 2
};

// Scenario (map) ordinals within a campaign, used by the new-map and
// condition-validation blocks; the campaign ordinals are
// customcampaign.h's ECampaignOrdinal.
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
    NEW_MAP_BONUS_NONE = 4
};

enum ENewMapHandicap {
    NEW_MAP_HANDICAP_NONE = 0,
    NEW_MAP_HANDICAP_MILD = 1,
    NEW_MAP_HANDICAP_SEVERE = 2
};

// readMapPlayerSlot reads a hero ID byte (0xff -> -1) and that hero's name
// into this vector. NH3API calls the owning vector
// TPlayerSlotAttributes::heroes, but its shared HeroIdentity facade labels
// the first word portrait.
struct type_map_hero_identity {
public:
    int m_heroId;
    std::string m_name;
};

// The map header's per-player hero customization record: the identity above
// plus one eight-player availability mask. The members are DIRECT rather
// than inherited. NH3API HeroIdentity::portrait/name and
// HeroPlayerInfo::players supply these semantic names.
struct type_map_hero_info {
public:
    int m_portrait;
    std::string m_name;
    std::bitset<kNumPlayers> m_players;
    // Map readers supply all three fields below; Dinkumware map insertion
    // copies the supplied value and does not default-construct this record.
    type_map_hero_info(int portrait, std::string name,
                       std::bitset<kNumPlayers> availability);
};

// Opaque bands remain opaque.
class CMapHeaderData {
public:
    class TPlayerSlotAttributes {
    public:
        unsigned char CanBeHuman;
        unsigned char CanBeComputer;
        int AIStrategy;
        // Complete's InitNewGame expansion zero-extends this nine-town
        // mask, as do the lobby consumers.
        unsigned short legal_alignments;
        unsigned char HasRandomAlignment;
        unsigned char GenerateHero;
        // CreateTownHeroes walks the eight slots with a 0x44-stride
        // induction pointer and feeds three fields of this dword to
        // GetTownId - the exact 10/10/4 signed bitfield triple type_point
        // already carries. CastleLoc keeps type_point's empty default
        // constructor. Complete split these two main-town fields out of
        // the opaque PC extension.
        bool m_hasMainTown;
        int m_mainTownType;
        type_point CastleLoc;
        signed char hasRandomHero;
        THeroID nonRandomHeroId;
        THeroID nonRandomHeroCustomPortrait;
        char nonRandomHeroCustomName[12];
        int m_defaultPlaceholders;
        // Hero IDs and names read from the map player slot.
        std::vector<type_map_hero_identity> m_heroes;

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
            m_defaultPlaceholders = 0;
        }

        void readMapPlayerSlot(TAbstractFile* infile, int mapVersion);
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
    // The Windows GetTeam body sign-extends each team byte.
    char numTeams;
    char teamInfo[kNumPlayers];
    int Size;
    bool HasTwoLayers;
    std::vector<THeroID> m_placeholders;
    // The defeat-hero ids are fixed independently by
    // AI_value_of_combat's two objective-bonus branches.
    VictoryConditionStruct m_victoryCondition;
    LossConditionStruct m_lossCondition;
    TPlayerSlotAttributes PlayerSlotAttributes[kNumPlayers];
    // And it belongs to THIS class, not to NewSMapHeader. Modelled on
    // NewSMapHeader instead, the map's ctor call lands in game::game and
    // shifts every construction after it.
    std::map<int, type_map_hero_info> m_heroPlayerSetups;
};

class NewSMapHeader : public CMapHeaderData {
public:
    std::string Name;
    std::string Description;
    std::bitset<kNumHeroes> m_availableHeroes;
    int Get(const char* path, const char* filename, int campaignMap);
    // Complete's scenario reader consumes the abstract stream and the
    // selected campaign-map ordinal.
    int Read(TAbstractFile* infile, int campaignMap);
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile, int saveVersion);
    static int __fastcall readString(TAbstractFile* infile, std::string& s);
    int readVictoryCondition(char type, TAbstractFile* infile);
    int readLossCondition(char type, TAbstractFile* infile);
    int saveVictoryCondition(char type, TAbstractFile* outfile);
    // Complete's saved-header reader carries the save version as a third
    // argument so pre-25 campaign hero ids can be remapped.
    int loadVictoryCondition(char type, TAbstractFile* infile,
                             int saveVersion);
    int saveLossCondition(char type, TAbstractFile* outfile);
    int loadLossCondition(char type, TAbstractFile* infile, int saveVersion);

    NewSMapHeader()
    {
        iVersion = 0;
        iDifficulty = 0;
        numPlayers = 0;
        minNumHumanPlayers = 0;
        maxNumHumanPlayers = 0;
        lastTownNameAssigned = 0;
        mapHasNotBeenSaved = 0;
        Name = "";
        Description = "";
    }

    void AssignData(CMapHeaderData* pData, char* sName, char* sDesc)
    {
        static_cast<CMapHeaderData&>(*this) = *pData;
        Name = sName;
        Description = sDesc;
    }

    void GetData(CMapHeaderData* pData, char* sName, char* sDesc);
};

// Game.h owns the town-definition record shared by map loading and towns.
class TownExtra {
public:
    TownExtra() {}
    int m_objRef;
    char playerOwner;
    char bCustomBuildings;
    // Six bytes of stream reach each of these two; the record keeps eight.
    __int64 BuildingBuiltMask;
    __int64 BuildingDisabledMask;
    char HasFort;
    char bCustomArmies;
    armyGroup townArmy;
    char bCustomName;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > cName;
    int townType;
    char bIsGrouped;
    // The map's per-town spell masks.
    std::bitset<kNumSpells> SpellDisabledMask;
    std::bitset<kNumSpells> m_fixedSpells;
};

// `mine` and `generator`, two of the four object-pool element types.

class generator {
public:
    signed char genClass;
    signed char genType;
    TCreatureType type[4];
    // Four SHORTS, not two ints: the constructor's fused loop walks
    // `type` by 4 and this row by 2 over the same four iterations.
    short population[4];
    armyGroup guards;
    unsigned char mapX;
    unsigned char mapY;
    unsigned char mapZ;

    generator();
    void Initialize(long new_owner);

    inline long get_owner() const { return playerOwner; }
    bool load(TAbstractFile* infile);
    // update_bonus's negative twin.
    inline void remove_bonus();
    bool save(TAbstractFile* outfile);
    inline void set_owner(long owner);
    void update_bonus();

protected:
    signed char playerOwner;
    signed char town_id;

public:
    void Grow(int unusedArg);
};

class mine {
public:
    // Lighthouse objects share the mine ownership pool so sea-mobility and
    // the overview can count them with the ordinary mine walk.
    enum EMineType {
        MINE_TYPE_LIGHTHOUSE = 100
    };
    signed char playerOwner;
    signed char type;
    unsigned char is_abandoned;
    armyGroup m_guards;
    // Map loading stores the trigger coordinate.
    unsigned char mapX;
    // Map loading stores the trigger coordinate.
    unsigned char mapY;
    // Map loading stores the trigger coordinate.
    unsigned char mapZ;

    mine()
        : playerOwner(-1), type(-1), is_abandoned(0)
    {
        mapX = -1;
        mapY = -1;
        mapZ = -1;
        m_guards.Initialize();
    }
};

class SGameSetupOptions {
public:
    signed char color[kNumPlayers];
    signed char handicap[kNumPlayers];
    TTownType alignment[kNumPlayers];
    signed char playerPos[kNumPlayers];
    signed char difficulty;
    char cFilename[251];
    char m_path[100];
    signed char canFlipFromToComputer[kNumPlayers];
    signed char curSelectedPlayer;
    signed char bThisFileInitialized;
    signed char initializationNumHumans;
    signed char turnDuration;
    int startingHero[kNumPlayers];
    signed char startingBonus[kNumPlayers];
    int save(TAbstractFile* outfile);

    SGameSetupOptions()
    {
        for (int i = 0; i < kNumPlayers; ++i) {
            color[i] = i;
            handicap[i] = 0;
            alignment[i] = TTownType(i % 9);
            playerPos[i] = i;
            canFlipFromToComputer[i] = i;
            startingHero[i] = -1;
            startingBonus[i] = 3;
        }
        difficulty = 0;
        turnDuration = 10;
        memset(cFilename, 0, sizeof(cFilename));
        memset(m_path, 0, sizeof(m_path));
        curSelectedPlayer = 0;
        bThisFileInitialized = 0;
        initializationNumHumans = 0;
    }
    int load(TAbstractFile* infile, int saveVersion);
};

struct CampaignScenarioPreview : public NewSMapHeader {
    SGameSetupOptions m_gameSetup;
    unsigned char m_available;
    // The briefing constructor's two availability tests read through
    // it.
    unsigned char isAvailable() const { return m_available; }
};

#include "gameversion.h"

class SavedGameHeader {
public:
    char id[kNumPlayers];
    int version;
    int m_gameVersion;
    NewSMapHeader m_mapHeader;
    SGameSetupOptions m_mapSetup;
    // Load normalizes the on-disk short with != 0 before storing this byte.
    bool m_campaignGame;
    SCampaign m_campaign;
    std::string m_fileName;
    int m_difficultyRating;
    int m_numDeadPlayers;
    unsigned char m_deadPlayer[kNumPlayers];
    int m_humanPlayer[kNumPlayers];
    int m_currentPlayer;
    SavedGameHeader();
    void Reset();
    int Save(TAbstractFile* outfile);
    int Load(TAbstractFile* infile);
};

struct TBlackMarket {
public:
    TArtifact artifacts[7];
};

class Sign {
public:
    unsigned char hasText;
    std::basic_string<char, std::char_traits<char>, std::allocator<char> > signText;

    Sign() : hasText(0) {}
};

enum type_action_type {
    const_initialization_action = 0,
    const_normal_action = 1,
    const_remote_action = 2,
    const_recorded_action = 3
};

// GetFlaggedObjectOwner reads the first byte as a signed owner and indexes
// records with a 0x40 stride. ProcessHover independently reaches the army at
// +4.
class garrison {
public:
    signed char playerOwner;
    armyGroup garrisonArmy;
    // AI_enter_garrison gates the troop grab on this byte being nonzero
    // - the AB/SoD "removable troops" property.
    unsigned char m_removableTroops;
    unsigned char mapX;
    unsigned char mapY;
    unsigned char mapZ;
};

struct AI {
public:
    float gameAttentionValue[3];
    float turnAttentionValue[3];
    long turnProductionResource[NUM_RESOURCES];
    double resource_value[NUM_RESOURCES];
    int average_resource_value;
    float turnValueOfAvgArtifact;
};

#pragma pack(push, 8)

class playerData {
public:
    // The width of the `heroes` row below, and the cap the game enforces
    // on it.
    enum {
        HERO_SLOT_COUNT = 8
    };
    signed char color;
    signed char numHeroes;
    int currHero;  // (Deactivate stores -1)
    THeroID heroes[HERO_SLOT_COUNT];
    // The two heroes the player's taverns are currently offering.
    // hero's own id with a stride of 4: two four-byte THeroID values.
    THeroID recruits[2];
    unsigned char startingNumHeroes;
    int personality;
#pragma pack(push, 1)
    signed char extraPuzzlePieces;
    type_point puzzle_guess;
    signed char iDeathCountDown;
    signed char numTowns;
    signed char currTown;  // (advManager::DeactivateCurrTown stores -1)
#pragma pack(pop)
    signed char towns[0x48];
    unsigned char placement_help_enabled;
    std::vector<type_point> shipyards;
    // The seven-resource row. Gold is index 6 (0x9c + 4*6 == 0xb4).
    long resources[NUM_RESOURCES];
    unsigned long MysticalGardenFlags;
    unsigned long MagicSpringFlags;
    unsigned long DeadGuyFlags;
    unsigned long LeanToFlags;
    // AssignNetInfo copies both out of a CNetPlayerInfo.
    unsigned long dpid;
    char cName[21];
    bool isLocal;
    bool isHuman;
    int quickCombat;
    std::bitset<12> m_assembledCombinations;

    playerData();
    AI ai;
    int load(TAbstractFile* infile, int saveVersion);
    // town::buy_building calls it on gpGame->players[owner] to split
    // the human and computer resource paths.
    bool IsHuman() const;
    int save(TAbstractFile* outfile);
    bool add_garrison_hero(town* our_town);
    bool HasMobileHero();
    int NextHero();
    int NextTown();
    int NumOfGivenArtifact(int iWhichArtifact) const;
    int FindHero(int id) const;
    int FindTown(int id) const;
    int BuildingsOwned(int townType, int buildingId, int mageLevel);
    bool IsLocalHuman() const;
    char* GetName();
    void SetName(char* cNewName);
    void AssignNetInfo(CNetPlayerInfo* pNetPlayerInfo);
    void GetNetInfo(CNetPlayerInfo* pNetPlayerInfo);
    void ClearNetInfo();
    bool HasCapitol();
    void Init();
    bool hasGivenArtifact(int artifact);
    void guess_grail_location(long player_id);
};
#pragma pack(pop)

class game;
extern game* gpGame;
extern playerData* gpCurPlayer;

// The game record.
class game {
public:
    game();
    ~game();
    struct TRumour {
        std::basic_string<char, std::char_traits<char>, std::allocator<char> > RumourText;
        unsigned char Unavailable;
    };
    heroWindow* newGameWin;
    unsigned char spellAllocInfo[kNumSpells];
    unsigned char m_spellDisabledInfo[kNumSpells];
    // It latches the "the Grail cannot be built in this town" message:
    // townmgr's handle_hall_click refuses to put the message up a second
    // time and sets the byte on the way out.
    bool bGrailAsked;
    // NewfullMap::Read and ::Load clear it.
    std::vector<TownExtra> townExtraPool;
    HeroExtra heroExtraPool[kNumHeroes];
    short difficultyRating;
    SCampaign sCampaign;
    signed char bNewCampaignStarted;
    // game::SaveGame strcpy's its `filename` argument here through gpGame
    // whenever the composed name is neither of the two general-text rows it
    // screens against, i.e. this is the remembered save name. The 0x15f
    // extent is the span up to numPlayers - but 351 is exactly the width of
    // SaveGame's own two stack buffers and of misc.h's gcRegAppPath.
    char cGameFilename[0x15f];
    signed char numPlayers;
    signed char numDeadPlayers;
    // Eight per-player disabled/dead flags. type_AI_player::end_turn
    // skips a gift candidate when the indexed byte is nonzero.
    signed char playerDead[kNumPlayers];
    // The calendar. calculate_demand gates on the day: from day five on,
    // current dwelling population is augmented by one growth cycle.
    unsigned short day;
    unsigned short week;
    unsigned short month;
    // Four bytes per player.
    char cUniqueSystemID[kNumPlayers][4];
    TArtifact marketArtifacts[7];
    // Map loading appends each black market and stores its index in the
    // map cell.
    std::vector<TBlackMarket> BlackMarkets;
    short ultimateX;
    short ultimateY;
    unsigned char ultimateZ;
    unsigned char ultimateRadius;
    unsigned char ultimateValid;

    int m_gameVersion;

    signed char bIsCheater;
    bool is_tutorial;
    SGameSetupOptions sSetup;
    NewSMapHeader sMapHeader;
    NewfullMap worldMap;
    playerData player[kNumPlayers];
    // The scenario's town pool, and it is a std::vector, not a bare
    // pointer - which is Dinkumware's own `size() { return _First == 0
    // ? 0 : _Last - _First; }`. town::can_build reads
    // gpGame->towns[this->id].builtThisTurn and town::Deallocate writes
    // gpGame->towns[this->id].owner, both with that same 360-byte
    // stride.
    std::vector<town> townPool;
    hero heroPool[kNumHeroes];
    // Complete extends the same status array to 156 heroes.
    signed char heroAllocInfo[kNumHeroes];
    // One eight-player eligibility mask per hero. GetStartingHeroId tests
    // the caller's player position through Dinkumware bitset::test(), and
    // the hero-placement path sets the same bit through bitset::set().
    std::bitset<kNumPlayers> m_heroPoolMap[kNumHeroes];
    unsigned char m_artifactUsed[kNumArtifacts];
    unsigned char m_artifactDisabled[kNumArtifacts];

private:
    unsigned char InfoFlags[32];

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
    // The map's obelisk count.
    char numObelisks;
    // One signed byte of per-player visit bits per obelisk;
    // GetNumObelisks tests `(1 << player) & flags[i]` over exactly 48
    // entries.
    char obeliskPool[0x30];
    char cCurRumour[0x12d];
    unsigned char rumourAllocInfo[0x100];
    std::vector<TRumour> MapRumours;
    char m_ssDisabled[kNumSecSkills];
    heroWindow* armyWindow;
    // InitVars clears it immediately before copying test.h3m into
    // setup.
    int viewFrame;
    // The teleporter pools, all std::vector<type_point>. The two arrays
    // are indexed by the monolith colour (`color << 4` in both wrappers)
    // and the gap between the three bases is 0x80 each, i.e. eight
    // vectors per array; the extent rides on that arithmetic, not on a
    // bound check. RandomizeEvents fills two_way_liths from LITH_TWOWAY
    // cells, lith_exits from LITH_ONEWAY_EXIT cells and whirlpools from
    // WHIRLPOOL cells, storing each cell's pool index in its extra info.

private:
    std::vector<type_point> two_way_liths[MONOLITH_POOL_COUNT];
    std::vector<type_point> lith_exits[MONOLITH_POOL_COUNT];

    std::vector<type_point> whirlpools;
    // Every subterranean gate's position, in map-scan order; each gate
    // cell's extra info is its index here.
    std::vector<type_point> underground_gates;

    // The index into underground_gates of each gate's partner, -1 until
    // match_underground_gates pairs it with the nearest unpaired gate on
    // the other level; get_underground_gate_exit follows it.
    std::vector<long> underground_gate_exits;
    // Recorded adventure actions.
    std::vector<type_event_record*> recorded_events;

public:
    // And it is the LAST member: game::~game opens its teardown here, at
    // the highest offset it touches, with the bare `operator
    // delete(_First)` plus the three-word zeroing that a Dinkumware
    // vector of a trivially destructible element emits - no `_Destroy`
    // loop at all.
    struct MonsterIdentifier {
        int m_identifier;
        type_point m_point;
    };
    std::vector<MonsterIdentifier> m_monsterIdentifiers;
    NewfullMap* GetWorldMapData();
    type_point getMonsterLocationByIdentifier(int identifier);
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
    void rehomeCampaignHeroSetup(int heroId);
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
    void SetRandomHeroArmies(int iHero, int bCheat,
                             bool minimal);
    int GetRandomNumTroops(int whichMon);
    TArtifact GetRandomArtifactId(int ArtifactClass);
    int SetupPuzzlePieces(int whichPlayer, int countOnly);
    void GiveArmy(armyGroup* thisMonInfo, int iMonType,
                  int iMonNum, int slot);
    int ExperienceValueOfStack(const armyGroup* whichGroup,
                               const hero* whichHero);
    void SetupTowns();
    void CheckHeroConsistency();
    void InsertObject(int x, int y, int z, int objType,
                      int objectIndex, int extraInfo);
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
    SpellID GetRandomSpell(std::bitset<5> spellLevels);
    SpellID GetRandomSpell(int level);
    void CreateTownHeroes(THeroID* startingHeroIds);
    static int __fastcall saveString(TAbstractFile* outfile, std::string& s);
    static int __fastcall loadString(TAbstractFile* infile, std::string& s);

private:
    int LoadRumours(TAbstractFile* infile);
    int SaveRumours(TAbstractFile* outfile);
    int LoadSignPool(TAbstractFile* infile);
    int SaveSignPool(TAbstractFile* outfile);

public:
    bool is_human_ally(int player_number) const;
    int getAlignment(int creature) const;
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
    bool get_random_lith(const std::vector<type_point>& points,
                                  type_point& result, long cell_type,
                                  long excluded) const;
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
    // DoEventCoverOfDarkness is its caller.
    void ResetVisibility(int start_x, int start_y, int z,
                         int whichPlayer, int range);
    void ResetAllPlayerVisibility();
    void TurnOnAIMusic();
    void TurnOffAIMusic();
    void SetupAdjacentMons();
    void ShowComputerScreen();
    // Open hands it the formatted turn banner and the acting game position
    // when the protocol is hotseat.
    void WaitForPlayer(char* cText, int iPlayer);
    int TransmitSaveGame(int iToWho, int thisPlayerDead,
                         bool inGame, bool makeOrig);
    int ReceiveSaveGame(int iFileSize, int iFullGameCRC, int iFromWho,
                        bool inGame, bool isDiff);
    void DoNewTurn();
    void ShowHeroesLogo();
    void SetMapSize(int width, int height);
    void CheckForTimeEvent();
    void GiveTimeEventReward(const TTimedEvent* thisEvent);
    void CheckForTownEvent();
    void GiveTownEventReward(const TTownEvent& thisEvent);
    bool IsHuman(int gamePos) const;

private:
    int LoadMinePool(TAbstractFile* infile, int saveVersion);

public:
    void recordMonsterIdentifier(int identifier, type_point point);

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
    void NewMap(TAbstractFile* mapFile, THeroID* playerHeroFaces,
                TCampaignBrief::ScenarioStruct* campaignContext, int gameVersion);
    bool NewMap(const char* mapPath, const char* mapName,
                THeroID* playerHeroFaces, int gameVersion);
    void SetupFirstPlayer();
    bool LoadMap(TAbstractFile* mapFile);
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

    // The Complete helpers clear_recruits and set_weekly_recruits are
    // called only by game methods.
    void set_weekly_recruits(int playerPos);

public:
    void RandomizeHeroPool();

private:
    void clear_recruits(THeroID recruits[2]);

public:
    void replace_recruit(int playerPos, long recruitSlot);
    bool GrowCoverOfDarkness();
    void InitNewGame(int difficulty, int campaignMap,
                     NewSMapHeader* mapHeader, TAbstractFile* infile);
    void ResetGame(int difficulty, int campaignMap, NewSMapHeader* defaultMapHeader);

private:
    int Save(TAbstractFile* outfile);
    void SetCannedRumour();
    void SetMapRumour();
    void SetSpecialRumour();

public:
    void clear_event_records();
    void record_show_hero(hero* who, char owner, type_point point,
                          bool reset);
    void ProcessRandomObjects();
    // The random-object pass and the monster roll it drives.
    TCreatureType GetRandomMonster(int minLevel, int maxLevel);
    int ComputeDailyGold(int iWhichPlayer, bool include_silo);
    void CancelComputerScreen();

private:
    void SetupNewRumour();

public:
    void MakeTerrainVisible(int whichPlayer, unsigned short visMask);
    // town::destroy_extra_capitol calls it, and ProcessRandomObjects
    // calls it once per random-object case.
    void ConvertObject(NewmapCell* tempCell);

private:
    void SetMarketArtifacts();
    void SetSummoningGenerators();

public:
    void record_hide_boat(boat* current_boat, unsigned char occupied,
                          THeroID occupyingHero);
    void record_move(hero* current_hero, int direction,
                     type_point destination);
    void record_player_death(char player_id);
    void record_teleport(hero* current_hero, type_point destination);
    void ShowLuckInfo(hero* thisHero, int iMBType);
    void ShowMoraleInfo(hero* thisHero, int iMBType);
    void record_hide_hero(hero* who, char newOwner,
                          unsigned char townGarrison);

    bool OnSameTeam(int player1, int player2) const
    {
        if (player1 < 0 || player2 < 0)
            return false;
        return sMapHeader.teamInfo[player1] == sMapHeader.teamInfo[player2];
    }
    bool isBaseCreature(TCreatureType creature) const
    {
        if (m_gameVersion == 0 && isBaseElemental(creature))
            return false;
        return ::IsBaseCreature(creature);
    }

    TCreatureType upgradedCreatureType(TCreatureType creature) const
    {
        if (m_gameVersion == 0 && isBaseElemental(creature))
            return eCreatureNone;
        return ::UpgradedCreatureType(creature);
    }
    TCreatureType downgradedCreatureType(TCreatureType creature) const
    {
        if (m_gameVersion == 0
            && (creature == eCreatureIceElemental
                || creature == eCreatureStormElemental
                || creature == eCreatureMagmaElemental
                || creature == eCreatureEnergyElemental))
            return eCreatureNone;
        return ::downgradedCreatureType(creature);
    }

    // Reject a negative team, scan its eight player slots, and call
    // gpGame->IsHuman on a member.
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

    inline bool IsComputerTeam(int teamNum) const
    {
        if (teamNum < 0)
            return false;
        return !IsHumanTeam(teamNum);
    }

    int GetTeam(int playerNum) const
    {
        if (playerNum < 0)
            return playerNum;
        return sMapHeader.teamInfo[playerNum];
    }

    // DispatchEvent's obelisk arm and MoveHero name this helper and its
    // nested GetTeam.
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

    // It marks the whole of playerNum's TEAM.

    void SetInfoFlag(const enum GlobalInfoFlags flag, const int playerNum)
    {
        if (playerNum < 0 || playerNum >= kNumPlayers)
            return;
        int team = GetTeam(playerNum);
        for (int i = 0; i < kNumPlayers; i++) {
            if (sMapHeader.teamInfo[i] == team)
                InfoFlags[flag] |= 1 << i;
        }
    }

    bool GetInfoFlag(const enum GlobalInfoFlags flag, const int playerNum) const
    {
        if (playerNum < 0 || playerNum >= kNumPlayers)
            return false;
        return (InfoFlags[flag] & (1 << playerNum)) != 0;
    }
    void play_recorded_events();
    bool replay_available() const;
    int GetNumThievesGuilds(int iWhichPlayer);

private:
    bool save_recorded_events(TAbstractFile* outfile);
    bool load_recorded_events(TAbstractFile* infile, int version);
    // Clears all eight players[i].shipyards and re-derives them by
    // sweeping the map, temporarily restoring any hero or boat
    // obscuring a cell so the shipyard underneath is visible.
    void setup_shipyards();

public:
    void ViewArmy(armyGroup& group, int iarmy, const hero* this_hero,
                  const town* this_town, int x, int y,
                  bool show_dismiss, bool isQuickView);
    void Overview();

    hero* GetHero(int which)
    {
        if (which == -1)
            return NULL;
        else
            return &heroPool[which];
    }

    hero& getHeroReference(int which)
    {
        return heroPool[which];
    }

    hero* GetCurrHero()
    {
        if (GetCurrHeroId() != -1)
            return &heroPool[GetCurrHeroId()];
        return NULL;
    }

    int GetCurrHeroId()
    {
        return gpCurPlayer->currHero;
    }

    town* GetTown(int which)
    {
        if (which == -1)
            return NULL;
        return &townPool[which];
    }

    // The const overload indexes directly; the non-const overload above
    // separately handles the -1 sentinel.
    const town* GetTown(int which) const { return &townPool[which]; }

    town* GetCurrTown()
    {
        if (GetCurrTownId() != -1)
            return &townPool[GetCurrTownId()];
        return NULL;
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

    inline const std::vector<type_point>& get_liths(long color) const;
    inline const std::vector<type_point>& get_lith_exits(long color) const;
    inline const std::vector<type_point>& get_whirlpools() const;

    void NextPlayer();

    int GetNumMapLevels() { return worldMap.GetNumLevels(); }
    void ShowScenInfo();
    NewmapCell* get_cell(type_point point);
    void GetLossConditionText(char* rText);
    void GetVictoryConditionText(char* rText);

    int getGameVersion() const { return m_gameVersion; }
};

// The five .def-name tables game::ConvertObject rewrites a converted
// object's CObjectType::ImageName from. Their sole reader in the whole
// image is that body. Contents read from the hash-verified image: the
// resource row is avtwood0/avtmerc0/avtore0/avtsulf0/avtcrys0/
// avtgems0/avtgold0.def in the seven-resource order the tree already
// uses, and the three town rows are AVCcast0..AVChfor0 (village),
// AVCcasx0..AVChforx (fort) and AVCcasz0..AVChforz (capitol), nine
// entries each in TTownType order. Names are house placeholders.
extern const char* gResourceSpriteFilenames[NUM_RESOURCES];
extern const char* gArtifactSpritePrefix;
extern const char* gTownSpriteNames[kNumTownTypes];
extern const char* gCastleSpriteNames[kNumTownTypes];
extern const char* gCapitolSpriteNames[kNumTownTypes];
// Calendar-state globals saved across advManager::LoadRemote. Enumerator names
// follow the PerWeek and DoNewTurn cases. Month state and the network fields
// are int.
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
// SavedGameHeader::Reset and game::Load copy it directly to/from the
// saved-header bool.
extern bool gbInCampaign;
extern int MAP_WIDTH;
extern int MAP_HEIGHT;
// NewMap's seven-resource rows, indexed by setup.difficulty.
extern int gInitResourcesHuman[][NUM_RESOURCES];
extern int gInitResourcesComputer[][NUM_RESOURCES];
// NewMap reads one dword per player here before narrowing the selected value
// into setup.startingBonus.
extern int ArtifactGoldResource[kNumPlayers];
// SetupFirstPlayer writes its first-human scan result here alongside
// gNetLocalGamePos.  StartLocalPlayerTurn and the remote turn handoff
// consume the same cell.
extern int g_playerTurn;
extern bool gbPlayerDrop;
extern int gHeroGoldCost;
extern int iWhichPlayerFoundGrail;
// One-byte session latch: the normal-victory paths in kb.cpp and remote.cpp
// set it and game::SetupOrigData clears it.
extern bool bDefeatedAllPlayers;
// Eight ints indexed by PLAYER, and readHeroData CONSUMES an entry. A
// reserved id therefore wins over GetStartingHeroId, exactly once.
// game::Init is what fills the array with -1 to begin with; this is the
// shared declaration.
extern THeroID playerHeroFaces[kNumPlayers];
extern int iCurHourGlassPhase;
extern int iSandAnim;
// game::Load's tail writes the pair one after the other and that is what separates
// them. The name is project-assigned.
extern unsigned char giCurPlayerBit;
// Defined in philai.cpp, called by game::NewMap and game::Load.
void __cdecl AI_examine_map();
extern int gbInNewGameSetup;

// --- the local-player pair, read by GetLocalPlayer and
// GetLocalPlayerGamePos (both in this TU). The mode selector they
// branch on is iMPNetProtocol, in netgame.h. The hot-seat game position
// of this machine's player - the dword eight bytes ahead of
// gpCurrentPlayer, and range-checked against [0,8) before use.
extern int giCurPlayer;

void StartAITheme();
// The same answer for every other protocol, handed back unchecked.
extern int giThisGamePos;

// forcefeedback.cpp's Immersion hooks, repeated from forcefeedback.h so the
// kbwin, cmbtmgr, spells, townmgr and drawing callers need not include the
// IFC SDK that header brings in.
bool initImmMouse(void* instance, void* hwnd);
void immMouseWindowMoved();
bool playImmEffect(const char* effectName, int count);

bool InitializeRandomTavernText();
void ComputeUALoc(int whichPlayer);

inline int SavedGameHeader::Load(TAbstractFile* infile)
{
    std::string openedName;
    bool inputWasProvided = infile != NULL;
    std::auto_ptr<TAbstractFile> ownedInput;
    int count;

    if (!inputWasProvided) {
        openedName = gpGame->sSetup.cFilename;
        chdir("games");
        try {
            infile = new TGzFile(openedName.c_str(), "rb");
            ownedInput = std::auto_ptr<TAbstractFile>(infile);
        }
        catch (const TGzFile::TOpenFailure&) {
            return -1;
        }
        chdir("..");
        if (!infile)
            return -1;
    }

    count = infile->read(id, sizeof(id));
    if (count < sizeof(id))
        return -1;

    version = readValue<int>(infile);
    if (version > 42)
        return -1;

    if (version >= 40) {
        m_gameVersion = readValue<int>(infile);
    } else {
        if (version < 25 && (version < 16 || version > 18))
            return -1;
        if (version <= 18)
            m_gameVersion = 0;
        else if (version <= 30)
            m_gameVersion = 1;
        else
            m_gameVersion = 2;
    }

    if (m_gameVersion == 1 &&
        g_installedGameContext == GAME_CONTEXT_SOD)
        return -1;

    char compatibilityBuffer[32];
    infile->read(compatibilityBuffer, sizeof(compatibilityBuffer));
    if (m_mapHeader.Load(infile, version) < 0)
        return -1;
    if (m_mapSetup.load(infile, version) < 0)
        return -1;

    m_campaignGame = readValue<short>(infile) != 0;
    if (m_campaignGame)
        m_campaign.load(infile, version);

    char fileNameBuffer[0x15f];
    infile->read(fileNameBuffer, sizeof(fileNameBuffer));
    m_fileName = fileNameBuffer;

    m_difficultyRating = readValue<short>(infile);
    m_numDeadPlayers = readValue<char>(infile);
    infile->read(m_deadPlayer, sizeof(m_deadPlayer));
    infile->read(m_humanPlayer, sizeof(m_humanPlayer));
    m_currentPlayer = readValue<int>(infile);

    if (!inputWasProvided)
        strcpy(m_mapSetup.cFilename, openedName.c_str());
    return 0;
}

// The two named calls are GetTeam followed by IsHumanTeam; this wrapper
// takes a player, not a team.
inline bool game::is_human_ally(int player_number) const
{
    return IsHumanTeam(GetTeam(player_number));
}

inline int game::getAlignment(int creature) const
{
    if (m_gameVersion == 0) {
        if (isBaseElemental(creature))
            return -1;
    }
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

inline short game::get_current_turn() const
{
    return day + (week - 1) * 7 + (month - 1) * 28;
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

inline void markGameAsCheated()
{
    gpGame->bIsCheater = 1;
    if (gbInCampaign)
        gpGame->sCampaign.bIsCheater = 1;
}

// --- type_creature_bank ---

class TCheatCode {
public:
    TCheatCode();

    TCheatCode(const char* _code) { encode(_code); }

    bool compare(const char* arg) const
    {
        return strcmpi(code, arg) == 0;
    }
    const char* GetCode() const;

private:
    void encode(const char* _code);
    static const char* a;
    static const char* b;
    char code[200];
};

inline void TCheatCode::encode(const char* _code)
{
    int i;
    for (i = 0; i < cppMin<int>(static_cast<int>(strlen(_code)),
                               static_cast<int>(sizeof code) - 1); i++) {
        if (isalpha(_code[i]))
            code[i] = b[tolower(_code[i]) - 'a'];
        else
            code[i] = _code[i];
    }
    code[i] = 0;
}

#endif
