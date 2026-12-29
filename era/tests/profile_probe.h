// Launcher probes use the installed profile and archives, without the headless fixtures.
#include "smackmgr.h"

// The same sheet names occur in Complete and in the expansion. Query
// the game loader so a stock sheet winning the search fails this probe.
static bool rosterSheet(const char* name, int required)
{
    CSprite* sprite = ResourceManager::PointToSpriteResource(name)
        ? ResourceManager::GetSprite(name) : NULL;
    int count = sprite ? sprite->GetNumFrames(0) : 0;
    bool ok = count >= required;
    if (sprite) {
        for (int i = 0; i < required && ok; ++i)
            ok = sprite->HasFrame(0, i) && sprite->GetFrame(0, i) != NULL;
        ok = ok && !sprite->HasFrame(0, -1) && !sprite->HasFrame(0, count)
            && !sprite->HasFrame(-1, 0) && !sprite->HasFrame(sprite->GetNumSeqs(), 0);
        ResourceManager::Dispose(sprite);
    }
    if (!ok)
        fprintf(stderr, "%s has %d frames, need %d usable frames\n", name, count, required);
    return ok;
}

static bool rosterSheets(bool expanded)
{
    int units = expanded ? kNumCreatureAndSiegeWeaponTypes : kNumCreatureTypes;
    return rosterSheet("TwCrPort.def", units + 2)
        && rosterSheet("CPRSMALL.DEF", units + 2)
        && (!expanded || rosterSheet("monprt44.def", units + 2))
        && rosterSheet("avwattak.def", units * 2);
}

// Read across the game's record boundaries. An empty vector must not
// reset zlib's checksum for the preceding part of the save.
static bool completeSaveStream(const char* filename)
{
    char path[MAX_PATH];
    if (!Era::savePath(path, filename))
        return false;
    try {
        TGzFile file(path, "rb");
        char block[8192];
        unsigned count = file.read(block, sizeof(block));
        if (!count)
            return false;
        do {
            if (count > sizeof(block))
                return false;
            count = file.read(block, sizeof(block));
        } while (count != 0);
        // zlib 1.1.3 reports a checksum failure on the next read.
        return file.read(block, 1) == 0;
    } catch (const TGzFile::TOpenFailure&) {
        return false;
    }
}

static bool inspectArmy(const char* owner, int index, const armyGroup& group)
{
    printf("%s%d.army=", owner, index);
    for (int j = 0; j < 7; ++j) {
        int id = group.armies[j];
        int count = id == eCreatureNone ? 0 : group.numTroops[j];
        if (id != eCreatureNone && (!Era::unitAvailable(id) || count <= 0)) {
            fprintf(stderr, "Invalid stack in %s %d, slot %d\n", owner, index, j);
            return false;
        }
        printf("%s%d:%d", j ? "," : "", id, count);
    }
    printf("\n");
    return true;
}

// Exercise a save made by the graphical game with the exact selected
// profile. No fixture or table overrides are installed by this entry point.
static bool inspectSave(const char* slot)
{
    if (!completeSaveStream(slot)) {
        fprintf(stderr, "Cannot read the complete save stream for %s\n", slot);
        return false;
    }
    if (!InitializeGeneralText() || !Era::loadCreatureTable()
        || !InitializeCreatureAnimationTraitsTable() || !InitializeArtifactTraitsTable()
        || !InitializeSSkillTraitsTable() || !InitializeSpellTraitsTable()
        || !initialize_ballistics_table() || !InitializeHeroClassTraitsTable()
        || !InitializeHeroTraitsTable() || !InitializeHeroSpecificAbilitiesTable()) {
        fprintf(stderr, "Cannot read the game tables\n");
        return false;
    }
    initialize_game_data();
    gpGame = new game;
    gpAdvManager = new advManager;
    gpSearchArray = new searchArray;
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    bool ok = gpGame->LoadGame(slot, 0, 0) != 0;
    if (ok) {
        printf("date=%d,%d,%d\nplayer=%d\nadvanced=%d\n",
               gpGame->month, gpGame->week, gpGame->day, giCurPlayer, Era::advancedClasses());
        printf("magicWeek=%d,%d\n", Era::read(Era::CurrentMagicWeek, 0),
               Era::read(Era::CurrentMagicWeek, 1));
        std::string choice = Era::presentChoice();
        for (unsigned int at = 0; at < choice.size(); ++at)
            if (choice[at] == '\n')
                choice[at] = '|';
        printf("rules=%s\n", choice.c_str());
        printf("scriptState=%d,%d,%d,%d\n", Era::read(Era::ScriptSeed, 0), Era::read(Era::Mithril, 0),
               Era::maxHeroes(), Era::weekly());
        printf("stock=");
        int i;
        for (i = 0; i < NUM_RESOURCES; ++i)
            printf("%s%d", i ? "," : "", gpCurPlayer->resources[i]);
        printf("\n");
        for (i = 0; i < gpCurPlayer->numHeroes; ++i) {
            const hero* h = gpGame->GetHero(gpCurPlayer->heroes[i]);
            printf("hero%d=%d,%d,%d,%d,%d,%d\n", i, h->id, h->mapX, h->mapY, h->mapZ,
                   h->currMobility, h->experience);
            if (!inspectArmy("hero", i, h->heroArmy))
                ok = false;
        }
        int owned = 0;
        for (i = 0; i < gpGame->townPool.size(); ++i) {
            const town& city = gpGame->townPool[i];
            if (city.playerOwner != giCurPlayer)
                continue;
            printf("town%d=%d,%d,%d,%d\n", owned, city.townType, city.mapX, city.mapY, city.population[0]);
            if (!inspectArmy("town", owned++, city.get_army()))
                ok = false;
        }
        int monsters = 0, extra = 0;
        const char* trace = getenv("H3ERA_TRACE_EVENTS");
        bool inspectMonsters = trace && !strcmp(trace, "1");
        for (int z = 0; z < gpGame->GetNumMapLevels(); ++z)
            for (int y = 0; y < MAP_HEIGHT; ++y)
                for (int x = 0; x < MAP_WIDTH; ++x) {
                    const NewmapCell* cell = gpGame->worldMap.cell(x, y, z);
                    if (cell->type != MONSTER || !cell->is_trigger)
                        continue;
                    if (inspectMonsters)
                        printf("monster.%d.%d.%d=%d,%d\n", x, y, z, cell->objectIndex, cell->monster_info.qty);
                    ++monsters;
                    if (cell->objectIndex >= eCreatureSupremeArchangel)
                        ++extra;
                    if (!Era::unitAvailable(cell->objectIndex) || !cell->monster_info.qty) {
                        fprintf(stderr, "Invalid monster %d at %d,%d,%d\n", cell->objectIndex, x, y, z);
                        ok = false;
                    }
                }
        printf("monsters=%d\nexpanded=%d\n", monsters, extra);
        Era::endScenario();
    } else {
        fprintf(stderr, "Game could not restore %s\n", slot);
    }
    delete gpSearchArray;
    delete gpAdvManager;
    delete gpGame;
    delete[] mapExtra;
    return ok;
}

static void closeProbeMedia()
{
    VideoShutDown();
    DeleteAnimHeaders();
    DeleteSoundHeaders();
}

// The launcher probe uses the Windows game and DLL. It can also check
// the installed archive indexes without starting graphics or the codecs.
static int inspectProfile(bool media, const char* slot = NULL)
{
    char assets[MAX_PATH];
    DWORD length = GetCurrentDirectoryA(MAX_PATH, assets);
    if (!length || length >= MAX_PATH || !Era::setupProfile() || !Era::profileDirectory()) {
        fprintf(stderr, "Missing or invalid H3ERA_PROFILE or working directory\n");
        return 2;
    }
    printf("profile=%s\nsaves=%s\nassets=%s\nmode=%s\n",
           Era::profileDirectory(), Era::fileDirectory("games"), assets,
           Era::profileConfig() ? "modded" : "vanilla");
    if (ResourceManager::ExpansionDirectory())
        printf("resources=%s\n", ResourceManager::ExpansionDirectory());
    if (!Era::preflightProfile()) {
        fprintf(stderr, "Profile failed, see %s\\era.log\n", Era::profileDirectory());
        return 3;
    }
    if (media) {
        ResourceManager::t_open_errors error;
        int source = CD_ROM_DATA_FILES_MISSING;
        bool opened = false;
        if (length <= 236) {
            ResourceManager::SetPath(".\\DATA\\");
            opened = ResourceManager::Open(true, true, &error) && OpenGameMedia(source);
            if (opened) {
                Era::prepareResources();
                bool expanded = Era::profileConfig() && modFile("WoG", "hmm35wog.pac");
                bool frames = rosterSheets(expanded);
                bool restored = frames && (!slot || inspectSave(slot));
                closeProbeMedia();
                if (!restored) {
                    ResourceManager::Close();
                    return frames ? 6 : 5;
                }
            }
            ResourceManager::Close();
        }
        if (!opened || source != CD_ROM_NOT_REQUIRED) {
            fprintf(stderr, "Cannot read the installed Complete archives in %s\\Data\n", assets);
            return 4;
        }
    }
    return 0;
}
