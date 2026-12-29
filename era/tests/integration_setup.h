// Game fixtures shared by the headless integration groups.
#ifdef __clang__
// LLD uses the newer delay-import ABI, which the VC6 SDK does not have.
// Any call into the optional graphics, audio or input DLLs is a test error.
extern "C" FARPROC WINAPI __delayLoadHelper2(void*, FARPROC*)
{
    fputs("Unexpected call to a media or force-feedback DLL\n", stderr);
    exit(1);
}
#endif

static int checks, failures;

namespace Headless { static void counted(int, int); }

static void check(bool result, const char* message)
{
    ++checks;
    printf("Checking %s\n", message);
    if (!result) {
        ++failures;
        printf("FAIL %s\n", message);
    }
    Headless::counted(checks, failures);
}

#include "headless.h"

// The original game's tables, beside the program. A group runs two folders below.
static const char* tableFolder()
{
    static const char* const folders[] = { ".\\Tables\\", "..\\..\\Tables\\" };
    static const char* found;
    for (int i = 0; i < 2 && !found; ++i)
        if (GetFileAttributesA((std::string(folders[i]) + "crtraits.txt").c_str()) != (DWORD)-1)
            found = folders[i];
    return found ? found : folders[0];
}

static void startingPlayers()
{
    for (int i = 0; i < kNumPlayers; ++i) {
        gpGame->player[i].Init();
        gpGame->player[i].color = i;
        gpGame->player[i].isLocal = gpGame->player[i].isHuman = (i == 0);
        gpGame->playerDead[i] = i != 0 && i != 5;
        for (int r = 0; r < NUM_RESOURCES; ++r)
            gpGame->player[i].resources[r] = 50;
    }
}

// The first day of a map: every hero is free and has the data of a new one.
static void firstDay()
{
    gpGame->month = gpGame->week = gpGame->day = 1;
    gpGame->iGameType = GAME_TYPE_SOD;
    for (int i = 0; i < kNumHeroes; ++i)
        gpGame->GetHero(THeroID(i))->initialize(THeroID(i));
    Era::startMemory();
}

class TestBattle {
    Era::BattleStorage m_storage;
    combatManager* saved;
    int previous;
    armyGroup groups[2];
public:
    combatManager* battle;
    TestBattle()
    {
        saved = gpCombatManager;
        previous = gConfig.QuickCombat;
        gConfig.QuickCombat = 1;
        battle = new combatManager;
        // TestBattle bypasses InitNonVisualVars and Open.
        battle->bBattleOver = 0;
        gpCombatManager = battle;
        // The hero that pays for a spell looks at the closed adventure map.
        static advManager map;
        gpAdvManager = &map;
        // The next stack of a person drops the keys that were pressed before.
        static inputManager keys;
        gpInputManager = &keys;
        // No adjacent aura sources in this isolated two-stack combat.
        memset(battle->gAdjacentIndex,-1,sizeof(battle->gAdjacentIndex));
        battle->m_magicTerrain = MAGIC_TERRAIN_INVALID;
        battle->bMoatOn = 0;
        battle->combatTown = NULL;
        battle->fortificationLevel = eFortificationNone;
        battle->Heroes[0] = battle->Heroes[1] = NULL;
        for (int side = 0; side < 2; ++side) {
            groups[side].Initialize();
            battle->ArmyGroups[side] = &groups[side];
        }
        battle->iPlayer[0] = 0;
        battle->iPlayer[1] = -1;
        battle->IsHuman[0] = gpGame->IsHuman(0);
        battle->IsHuman[1] = false;
        battle->numArmies[0] = battle->numArmies[1] = 1;
        battle->InPlacementPhase = 0;
        battle->bMoatOn = 0;
        battle->combatTown = NULL;
        int i;
        for (i = 0; i < COMBAT_GRID_CELLS; ++i) {
            battle->cell[i].iBodiesInHex = 0;
            battle->cell[i].armyGroup = -1;
            battle->cell[i].armyIndex = -1;
            battle->cell[i].attributes = 0;
            battle->cell[i].obstacleIndex = -1;
        }
        for (i = 0; i < combatManager::MAX_COMBAT_ARMIES; ++i) {
            battle->Armies[0][i].armyType = eCreatureNone;
            battle->Armies[1][i].armyType = eCreatureNone;
        }
    }
    void retry() { m_storage.retry(); }
    ~TestBattle()
    {
        delete battle;
        gpCombatManager = saved;
        gConfig.QuickCombat = previous;
    }
};

static bool modFile(const char* mod, const char* name)
{
    if (GetFileAttributesA((std::string(tableFolder()) + name).c_str()) != (DWORD)-1)
        return true;
    std::string file = std::string("Mods\\") + mod + "\\Data\\" + name;
    if (GetFileAttributesA(file.c_str()) != (DWORD)-1)
        return true;
    const char* root = ResourceManager::ExpansionDirectory();
    return root && GetFileAttributesA((std::string(root) + "\\" + file).c_str()) != (DWORD)-1;
}

static void loadEmptySurface(bool underground = false)
{
    // Dirt, no templates, no objects, no timed events.
    // Saves take these dimensions from the header, just as a real scenario does.
    MAP_WIDTH = MAP_HEIGHT = gpGame->sMapHeader.Size = 36;
    gpGame->sMapHeader.HasTwoLayers = underground;
    {
        enum { Layer = 36 * 36 * 7 };
        static char map[2 * Layer + 3 * sizeof(int)];
        TGzFile file("surface-test.gz", "wb6");
        file.write(map, sizeof(map) - (underground ? 0 : Layer));
    }
    {
        TGzFile file("surface-test.gz", "rb");
        check(gpGame->worldMap.Read(&file, 36, underground, game::MapVersion) == 0,
              "load headless scenario surface");
    }
}

static hero* mapHero(THeroID id, int owner, int level, int skill, int rank)
{
    hero* who = gpGame->GetHero(id);
    who->initialize(id);
    HeroExtra setup;
    setup.initialize(id);
    setup.Owner = char(owner);
    setup.m_customPrimarySkills = true;
    int i;
    for (i = 0; i < kNumPrimarySkills; ++i)
        setup.m_primarySkills[i] = (unsigned char)(5 + i);
    setup.bCustomSecondarySkills = true;
    setup.NumSecondarySkills = 1;
    setup.secondarySkill[0] = char(skill);
    setup.secondarySkillLevel[0] = char(rank);
    setup.m_customExperience = level > 1;
    setup.Experience = hero::GetExperience(level);
    who->initialize(&setup);
    return who;
}

template <class From, class To> static void replaceMember(From from, To to)
{
    union { From member; void* code; } a;
    union { To member; void* code; } b;
    a.member = from;
    b.member = to;
    Headless::replace(a.code, b.code);
}

static TSpellTraits s_originalSpells[kNumSpellsAndCreatureEffects];

// The state every group begins with: the game's tables and two players, a person and a computer.
static bool prepare(bool useSprites)
{
    // playerData::Init reads the localized default player name.
    std::string rows;
    for (int line = 0; line <= GENERAL_TEXT_DEFAULT_PLAYER_NAME; ++line)
        rows += line == GENERAL_TEXT_SPELL_DAMAGE_DESCRIPTION_FORMAT ? "Damage %d\r\n" : "Player\r\n";
    static TTextResource text("GENRLTXT.TXT", rows.size(), rows.c_str());
    GameText = &text;
    gpGame = new game;
    for (int good = 0; good <= ABANDONED; ++good)
        gResourceNames[good] = "Resource";
    // A player without a name of its own is called by its color.
    for (int hue = 0; hue < kNumPlayers; ++hue)
        gColors[hue] = "Color";
    if (GetFileAttributesA((std::string(tableFolder()) + "crtraits.txt").c_str()) == (DWORD)-1 ||
        GetFileAttributesA((std::string(tableFolder()) + "objnames.txt").c_str()) == (DWORD)-1) {
        check(false, "the English tables of the game are in Tables (era/tests/traits.py writes them)");
        return false;
    }
    ResourceManager::SetPath(tableFolder());
    // TObjectType caches its dimensions at the first read of a picture.
    // Load the sprite masks before read_base_types() populates that cache.
    if (useSprites && !ResourceManager::Open(true, false, NULL)) {
        check(false, "stage the two sprite archives with era/tests/traits.py");
        return false;
    }
    check(Era::setupProfile(), "resource directory fits the game file readers");
    Era::prepareResources();
    // The generator files prototypes by base type. Without this table
    // every prototype is filed under type zero, including all towns.
    InitializeAdvObjectTypeTraitsTable();
    check(Era::loadCreatureTable(), "creatures");
    check(InitializeCreatureAnimationTraitsTable(), "animations");
    check(InitializeArtifactTraitsTable(), "artifacts");
    check(InitializeSSkillTraitsTable(), "skills");
    check(InitializeSpellTraitsTable(), "spells");
    bool validSpells=true;
    for (int spell=0; spell<kNumSpellsAndCreatureEffects; ++spell) {
        const TSpellTraits& info=akSpellTraits[spell];
        if (info.m_level<0 || info.m_level>5) {
            printf("spell %d level %d\n",spell,info.m_level);
            validSpells=false;
        }
        for (int town=0; town<kNumTownTypes; ++town)
            if (unsigned(info.m_townGetsItChance[town])>100) {
                printf("spell %d town %d chance %d\n",spell,town,info.m_townGetsItChance[town]);
                validSpells=false;
            }
    }
    check(validSpells,"spell data fits the script interface");
    memcpy(s_originalSpells,akSpellTraits,sizeof(s_originalSpells));
    check(initialize_ballistics_table(), "movement table");
    check(InitializeHeroClassTraitsTable(), "class traits");
    check(InitializeHeroTraitsTable(), "hero traits");
    check(InitializeHeroSpecificAbilitiesTable(), "specialties");
    initialize_game_data();
    // Map loading would populate these restrictions before the first turn.
    memset(gpGame->m_spellDisabledInfo,false,sizeof(gpGame->m_spellDisabledInfo));
    startingPlayers();
    loadEmptySurface();
    gpGame->worldMap.read_base_types();
    return failures == 0;
}

static void testProfile(const char* modules, void (*run)(), bool useSprites)
{
    char dir[MAX_PATH];
    if (!Headless::profileFolder(dir)) {
        check(false,"create temporary rule profile");
        return;
    }
    std::string path(dir);
    FILE* config = fopen((path+"\\era.cfg").c_str(),"wb");
    if (config) {
        fputs(modules,config);
        fclose(config);
    }
    SetEnvironmentVariableA("H3ERA_PROFILE",dir);
    // Load the expansion under the active profile before parsing the
    // object templates. An adjacent era.cfg is never required in the lab.
    const bool ok = config && prepare(useSprites) && Era::preflightProfile();
    check(ok,modules);
    if (ok) {
        Era::beginScenario(false);
        firstDay();
        const int before = checks;
        run();
        printf("%d gameplay checks\n", checks - before);
        if (checks == before)
            check(false, "the group ran no gameplay checks");
        Era::endScenario();
    }
    SetEnvironmentVariableA("H3ERA_PROFILE",NULL);
    Era::setupProfile();
    DeleteFileA((path+"\\era.cfg").c_str());
    DeleteFileA((path+"\\era.log").c_str());
    // The answers at the start of a map.
    DeleteFileA((path+"\\wog.ini").c_str());
    DeleteFileA((path+"\\advanced classes.ini").c_str());
    RemoveDirectoryA((path+"\\Games").c_str());
    RemoveDirectoryA((path+"\\random_maps").c_str());
    check(RemoveDirectoryA(dir)!=0,"release temporary rule profile");
}
