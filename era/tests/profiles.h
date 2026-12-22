// Called from the game integration executable with an installed era.pack
// and a different manual era.cfg beside it.
#include "era_profile.h"
#include "expansion.h"
#include "era_options.h"
#include "customcampaign.h"
#include "hiscore.h"
#include "text.h"
#include "advmgr.h"
#include "misc.h"
#include "smackmgr.h"
#include "resourcemanager_archive.h"
#include "lodfile.h"

extern char suffix[];
bool SavedGameExists(char* filename);
void WriteHighScores();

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

static bool expansionAnimations()
{
    for (int id = eCreatureSupremeArchangel; id <= eCreatureDracolich; ++id) {
        const TCreatureTypeTraits& unit = akCreatureTypeTraits[id];
        const char* name = unit.m_sprite_name;
        CSprite* sprite = name && ResourceManager::PointToSpriteResource(name)
            ? ResourceManager::GetSprite(name) : NULL;
        bool ranged = (unit.attributes & creatureShootingArmy) != 0;
        bool ok = Era::unitAvailable(id) && ranged == (unit.numShots > 0)
            && sprite && sprite->HasFrame(cs_wait, 0)
            && sprite->HasFrame(cs_walk, 0) && sprite->HasFrame(cs_wince, 0)
            && sprite->HasFrame(cs_death, 0);
        for (int dir = 0; dir < 3 && ok; ++dir)
            ok = sprite->HasFrame(cs_attack_ur + dir, 0)
                && (!ranged || sprite->HasFrame(cs_range_ur + dir, 0));
        if (sprite)
            ResourceManager::Dispose(sprite);
        if (!ok) {
            fprintf(stderr, "Incorrect attack type or missing animation for unit %d (%s)\n", id, name ? name : "no sprite");
            return false;
        }
    }
    return true;
}

static void closeProbeMedia()
{
    VideoShutDown();
    DeleteAnimHeaders();
    DeleteSoundHeaders();
}

static bool inspectSave(const char* slot);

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

static bool writeArchiveFixture(const char* path, const LODHeader& header, const LODEntry* index)
{
    FILE* file = fopen(path, "wb");
    if (!file)
        return false;
    bool ok = fwrite(&header, sizeof(header), 1, file) == 1
        && fwrite(index, sizeof(LODEntry), 2, file) == 2 && fputc(42, file) != EOF;
    return fclose(file) == 0 && ok;
}

static void checkArchiveIndex()
{
    const char* path = "Data\\Optional.pac";
    LODHeader header;
    header.version = 200;
    header.numEntries = 2;
    LODEntry index[2];
    strcpy(index[0].name, "empty");
    strcpy(index[1].name, "sample");
    index[1].offset = sizeof(header) + sizeof(index);
    index[1].size = 1;
    unsigned char data;
    LODFile archive;
    check(writeArchiveFixture(path, header, index) && !archive.open(path, 1)
          && archive.exist("empty") && archive.pointAt("sample")
          && !archive.read(&data, 1) && data == 42,
          "read a PAC with an empty entry beside real data");
    archive.clear();
    index[1].csize = 2;
    check(writeArchiveFixture(path, header, index) && archive.open(path, 1),
          "reject a packed item extending past the archive");
    index[1].csize = 0;
    --index[1].offset;
    check(writeArchiveFixture(path, header, index) && archive.open(path, 1),
          "reject an item overlapping the LOD directory");
    ++index[1].offset;
    header.numEntries = INT_MAX;
    check(writeArchiveFixture(path, header, index) && archive.open(path, 1),
          "reject an oversized directory before allocation");
    header.numEntries = 2;
    memset(index[1].name, 'x', sizeof(index[1].name));
    check(writeArchiveFixture(path, header, index) && archive.open(path, 1),
          "reject a non-terminated LOD name");
    archive.clear();
    DeleteFileA(path);
}

template<class Entry>
static bool writeMediaFixture(const char* path, const Entry& entry, int count)
{
    FILE* file = fopen(path, "wb");
    if (!file)
        return false;
    bool ok = fwrite(&count, sizeof(count), 1, file) == 1
        && fwrite(&entry, sizeof(entry), 1, file) == 1 && fputc(42, file) != EOF;
    return fclose(file) == 0 && ok;
}

// Under the temporary asset directory only. Each index points to one
// synthetic byte. Opening an index needs neither codecs nor game artwork.
static void checkInstalledMedia()
{
    if (!CreateDirectoryA("Data", NULL)) {
        check(false, "temporary local media directory");
        return;
    }
    checkArchiveIndex();
    const char* video = "Data\\Video.vid";
    const char* expansionVideo = "Data\\H3ab_ahd.vid";
    const char* sound = "Data\\Heroes3.snd";
    const char* expansionSound = "Data\\H3ab_ahd.snd";
    AnimHeaderStruct clip = { "sample.smk", sizeof(int) + sizeof(AnimHeaderStruct) };
    SoundHeaderStruct sample = { "sample", sizeof(int) + sizeof(SoundHeaderStruct), 1 };
    bool files = writeMediaFixture(video, clip, 1)
        && writeMediaFixture(expansionVideo, clip, 1)
        && writeMediaFixture(sound, sample, 1)
        && writeMediaFixture(expansionSound, sample, 2);
    int source = CD_ROM_DATA_FILES_MISSING;
    check(files && !OpenGameMedia(source) && source == CD_ROM_DATA_FILES_MISSING
          && !g_installedSmackIndex && !SoundHeader,
          "reject a truncated sound index and release installed media");
    sample.size = 2;
    check(files && writeMediaFixture(expansionSound, sample, 1) && !OpenGameMedia(source),
          "reject a sound that extends past the archive");
    sample.size = 1;
    --clip.offset;
    check(files && writeMediaFixture(expansionSound, sample, 1)
          && writeMediaFixture(video, clip, 1) && !OpenGameMedia(source),
          "reject a movie overlapping the video directory");
    ++clip.offset;
    bool opened = files && writeMediaFixture(video, clip, 1) && OpenGameMedia(source);
    check(opened && source == CD_ROM_NOT_REQUIRED && !AnimFile && g_discSoundFile == INVALID_HANDLE_VALUE
          && g_installedSmackCount == 1 && g_armageddonSmackEntryCount == 1
          && numSound == 1 && numSoundCD == 1
          && !strcmp(g_installedSmackIndex[0].filename, clip.filename)
          && !strcmp(SoundHeaderCD[0].filename, sample.filename),
          "open Complete from installed video and sound archives");
    if (opened)
        closeProbeMedia();
    DeleteFileA(video);
    DeleteFileA(expansionVideo);
    DeleteFileA(sound);
    DeleteFileA(expansionSound);
    check(RemoveDirectoryA("Data") != FALSE, "release installed media");
}

static void checkAssetFolder(const std::string& root)
{
    char before[MAX_PATH], current[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, before);
    if (!SetCurrentDirectoryA(root.c_str())) {
        check(false, "temporary game directory");
        return;
    }
    checkInstalledMedia();
    t_campaign_header missing("profile.h3c");
    bool found = missing.open();
    GetCurrentDirectoryA(MAX_PATH, current);
    check(!found && missing.get_error() == t_campaign_header::CAMPAIGN_FILE_OPEN_FAILED
          && !stricmp(current, root.c_str()), "missing Maps folder preserves the asset directory");
    if (CreateDirectoryA((root + "\\Maps").c_str(), NULL)) {
        // A version below four proves that the campaign reader found
        // this file and stops it before any region data is needed.
        std::string fixture = root + "\\Maps\\profile.h3c";
        {
            TGzFile file(fixture.c_str(), "wb6");
            int version = 3;
            file.write(&version, sizeof(version));
        }
        {
            t_campaign_header present("profile.h3c");
            check(!present.open() && present.get_error() == t_campaign_header::CAMPAIGN_FILE_VERSION_UNSUPPORTED,
                  "campaign file read from the installed Maps folder");
        }
        DeleteFileA(fixture.c_str());
        RemoveDirectoryA((root + "\\Maps").c_str());
    } else {
        check(false, "temporary Maps directory");
    }
    SetCurrentDirectoryA(before);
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

static void checkFailedSave()
{
    char path[MAX_PATH], work[MAX_PATH];
    if (!Era::savePath(path, "Quick.GM1")) {
        check(false, "resolve the existing save for failed replacements");
        return;
    }
    {
        Era::PendingSave pending(path);
        strcpy(work, pending.path());
        TGzFile file(work, "wb6");
        file.write("partial", 7);
        // A serializer failed before it could finish the new game.
    }
    check(GetFileAttributesA(work) == (DWORD)-1 && completeSaveStream("Quick.GM1"),
          "abandoning a partial save removes its file and preserves the old slot");

    {
        Era::PendingSave pending(path);
        strcpy(work, pending.path());
        // Force a write failure without exhausting the player's storage.
        TGzFile file(work, "rb");
        check(file.write("partial", 7) == 0 && file.write("more", 4) == 0 && !pending.commit(file),
              "a failed stream cannot publish a later write or a successful close");
    }
    check(GetFileAttributesA(work) == (DWORD)-1 && completeSaveStream("Quick.GM1"),
          "a failed write leaves a complete slot and no temporary file");

    HANDLE reader = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (reader == INVALID_HANDLE_VALUE) {
        check(false, "lock an existing slot against replacement");
        return;
    }
    {
        Era::PendingSave pending(path);
        strcpy(work, pending.path());
        TGzFile file(work, "wb6");
        check(file.write("finished", 8) == 8 && !pending.commit(file),
              "a locked destination rejects even a complete replacement");
    }
    CloseHandle(reader);
    check(GetFileAttributesA(work) == (DWORD)-1 && completeSaveStream("Quick.GM1"),
          "a rejected replacement leaves the original slot readable");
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
    if (!InitializeGeneralText() || !InitializeCreatureTypeTraitsTable()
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
        printf("stock=");
        int i;
        for (i = 0; i < NUM_RESOURCES; ++i)
            printf("%s%ld", i ? "," : "", gpCurPlayer->resources[i]);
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

static void reloadProfileSave(const char* filename, int gold, bool campaign)
{
    check(completeSaveStream(filename), "profile save has a continuous gzip checksum");
    gpGame->player[0].resources[GOLD] = 0;
    gpGame->day = 1;
    mapExtra[47] = 0;
    Era::clearState();
    check(gpGame->LoadGame(filename, 0, 0) && gbInCampaign == campaign
          && (!campaign || (gpGame->sCampaign.CampaignFilename == "fixture.h3c"
                            && gpGame->sCampaign.get_scenario_id() == 2))
          && gpGame->day == 5 && mapExtra[47] == 3 && gpCurPlayer == &gpGame->player[0]
          && gpCurPlayer->resources[GOLD] == gold && Era::generatedMap() == !campaign
          && Era::maxHeroes() == 3 && Era::read(Era::Mithril, 0) == 42, filename);
}

// LoadGame restarts the script VMs and can reseed the game's RNG. Keep the
// operation sequence independent so a failure can be replayed by seed.
static int saveDraw(unsigned& state, int bound)
{
    state = state * 1664525u + 1013904223u;
    return (state >> 8) % bound;
}

struct WoGSave {
    int turn, gold, mana, troops, spell, mark;
    int seed, unit, experience, curses, goods, coffer, value, week;

    bool prepare(unsigned& random, int write)
    {
        const SpellID options[] = {eSpellEarthquake, eSpellMagicBolt, eSpellLightningBolt,
                                   eSpellCurse, eSpellWeakness, eSpellMuckAndMire};
        turn = 1 + saveDraw(random, 365);
        gold = saveDraw(random, 2000000);
        mana = saveDraw(random, 500);
        troops = 1 + saveDraw(random, 50000);
        spell = options[saveDraw(random, 6)];
        mark = saveDraw(random, 512);
        gpGame->month = 1 + (turn-1) / 28;
        gpGame->week = 1 + (turn-1) / 7 % 4;
        gpGame->day = 1 + (turn-1) % 7;
        gpCurPlayer->resources[GOLD] = gold;
        hero* who = gpGame->GetHero(eHeroSolmyr);
        who->heroArmy.armies[0] = eCreaturePikeman;
        who->heroArmy.numTroops[0] = troops;
        who->mana = mana;
        who->remove_artifact(eArtifactSlotMisc1);
        if (!who->equip_artifact(type_artifact(SpellID(spell)), eArtifactSlotMisc1))
            return false;
        mapExtra[47] = mark;

        // Alternate between occupied fields and a save with no ERA trailer.
        // Overwriting one of the slots must never change its siblings.
        Era::clearWeek();
        Era::clearState();
        seed = 0;
        unit = -1;
        experience = curses = goods = coffer = value = week = 0;
        if (write % 4 == 2)
            return true;
        seed = 11 + saveDraw(random, 45);
        unit = saveDraw(random, 112);
        experience = saveDraw(random, 5001);
        curses = saveDraw(random, 16);
        goods = saveDraw(random, 1000);
        coffer = 1 + saveDraw(random, 3);
        value = saveDraw(random, 1000000) - 500000;
        week = saveDraw(random, 2);
        int key = eHeroSolmyr * 8;
        int tile = Era::tile(type_point(11,1,0));
        Era::store(Era::ScriptSeed, 0, seed);
        Era::store(Era::HenchState, key, unit+1);
        Era::store(Era::HenchState, key+1, 2);
        Era::store(Era::HenchState, key+2, experience);
        Era::store(Era::ChestHex, eHeroSolmyr, curses);
        Era::store(Era::CaveGoods, key+GOLD, goods);
        Era::store(Era::Coffer, tile, coffer);
        Era::store(Era::CofferSeed, tile*8, value);
        Era::store(Era::WeekSchedule, 0, 1);
        Era::store(Era::WeekSchedule, 1, week);
        Era::store(Era::WeekSchedule, 2, 2);
        Era::loadWeek();
        return true;
    }

    const char* mismatch(const int* attack, bool loading) const
    {
        // LoadGame rebuilds the guard bit with SetupAdjacentMons. Our map
        // has no monsters. Preserve the eight player visibility bits.
        int expected = loading ? mark & ~MAP_EXTRA_MONSTER : mark;
        if (gbInCampaign || gpGame->get_current_turn() != turn || mapExtra[47] != expected ||
            gpCurPlayer != &gpGame->player[0] || gpCurPlayer->resources[GOLD] != gold) {
            printf("turn %d/%d marker %u/%d gold %ld/%d campaign %d active %d\n",
                   gpGame->get_current_turn(), turn, unsigned(mapExtra[47]), expected,
                   gpGame->player[0].resources[GOLD], gold, int(gbInCampaign),
                   int(gpCurPlayer == &gpGame->player[0]));
            return "map or player";
        }
        hero* who = gpGame->GetHero(eHeroSolmyr);
        const type_artifact& item = who->get_artifact(eArtifactSlotMisc1);
        if (who->heroArmy.armies[0] != eCreaturePikeman || who->heroArmy.numTroops[0] != troops ||
            who->mana != mana || item.type != eArtifactSpellScroll || item.spell != spell)
            return "hero, army or scroll";
        Era::Henchman npc;
        if (!Era::henchState(eHeroSolmyr,npc) || npc.unit != unit ||
            npc.status != (seed ? 2 : 0) || npc.experience != experience)
            return "henchman";
        int tile = Era::tile(type_point(11,1,0));
        if (Era::read(Era::ScriptSeed,0) != seed || Era::read(Era::ChestHex,eHeroSolmyr) != curses ||
            Era::read(Era::CaveGoods,eHeroSolmyr*8+GOLD) != goods ||
            Era::read(Era::Coffer,tile) != coffer || Era::read(Era::CofferSeed,tile*8) != value)
            return "seed, curse, cave or chest";
        for (int id = 0; id < 2; ++id) {
            bool applies = seed && week == id;
            int extra = applies ? attack[id] / 3 : 0;
            if (Era::weekBonus(id) != applies || akCreatureTypeTraits[id].attackSkill != attack[id]+extra)
                return "missing or accumulated week bonus";
        }
        return NULL;
    }
};

static void checkWoGSaveSequence()
{
    const char* overrideSeed = getenv("H3ERA_TEST_SEED");
    unsigned seed = overrideSeed ? strtoul(overrideSeed, NULL, 10) : 2306;
    unsigned random = seed;
    WoGSave slots[3];
    int writes = 0, loads = 0;
    Era::clearWeek();
    int attack[] = {akCreatureTypeTraits[0].attackSkill, akCreatureTypeTraits[1].attackSkill};
    gpGame->GetHero(eHeroSolmyr)->initialize(eHeroSolmyr);
    const char* paths[] = {"WoG0.GM1", "WoG1.GM1", "WoG2.GM1"};
    // Fill each slot, rewind across all three, then branch and overwrite.
    // Always read every surviving slot once more at the end.
    int step;
    for (step = 0; step < 51; ++step) {
        int index;
        if (step < 3)
            index = step;
        else if (step < 6)
            index = 5-step;
        else if (step >= 48)
            index = step-48;
        else
            index = saveDraw(random, 3);
        const char* filename = paths[index];
        const char* failure = NULL;
        bool writing = step < 3 || (step >= 6 && step < 48 && saveDraw(random, 2));
        if (writing) {
            bool compress = writes < 2 ? writes != 0 : saveDraw(random, 2) != 0;
            if (!slots[index].prepare(random, writes) ||
                !gpGame->SaveGame(filename, true, true, compress, false) || !completeSaveStream(filename))
                failure = "write or checksum";
            ++writes;
        } else {
            // Leave all current values in place so stale state is observable.
            if (!gpGame->LoadGame(filename, 0, 0))
                failure = "load";
            ++loads;
        }
        if (!failure)
            failure = slots[index].mismatch(attack, !writing);
        if (failure) {
            printf("WoG save seed %u step %d slot %d failed at %s\n", seed, step, index, failure);
            break;
        }
    }
    printf("WoG save seed %u: %d writes and %d loads\n", seed, writes, loads);
    check(step == 51, "WoG save sequence restores slot contents, script state and live weekly bonuses");
    for (int i = 0; i < 3; ++i) {
        char path[MAX_PATH];
        if (Era::savePath(path, paths[i]))
            DeleteFileA(path);
    }
}

// Use a clean game so all three normal filename suffixes pass through
// the real writer and reader. The campaign-win save path skips adventure UI.
static void createProfileSaves(const std::string& longest)
{
    game* previous = gpGame;
    unsigned short* previousExtra = mapExtra;
    int width = MAP_WIDTH, height = MAP_HEIGHT, humans = giNumHumanPlayers;
    bool campaign = gbInCampaign;
    advManager* previousAdv = gpAdvManager;
    searchArray* previousSearch = gpSearchArray;
    playerData* previousPlayer = gpCurPlayer;
    int current = giCurPlayer, watch = giCurWatchPlayer, show = bShowIt, over = gbGameOver;
    unsigned char playerBit = giCurPlayerBit, watchBit = giCurWatchPlayerBit;
    gpGame = new game;
    mapExtra = NULL;
    gpAdvManager = new advManager;
    gpSearchArray = new searchArray;
    giCurPlayer = 0;
    gbGameOver = 0;
    gpCurPlayer = &gpGame->player[0];

    // The test without game data has the built-in traits, but the
    // localized names used by SetupOrigData normally come from HOTRAITS.
    extern THeroTraits g_heroTraitsStorage[kNumHeroPortraits];
    const char* names[kNumHeroes];
    int i;
    for (i = 0; i < kNumHeroes; ++i) {
        names[i] = akHeroTraits[i].m_name;
        if (!names[i])
            g_heroTraitsStorage[i].m_name = "Hero";
    }
    gpGame->SetupOrigData();
    startingPlayers();
    loadEmptySurface();
    giNumHumanPlayers = 1;
    gbInCampaign = false;
    gpGame->iGameType = GAME_TYPE_SOD;
    gpGame->sMapHeader.Name = "Selected profile";
    gpGame->sMapHeader.Size = MAP_WIDTH;
    gpGame->sMapHeader.IsPlayable = 1;
    gpGame->sMapHeader.HasTwoLayers = false;
    gpGame->sMapHeader.numTeams = 0;
    gpGame->sMapHeader.m_maxHeroLevel = 0;
    strcpy(gpGame->sSetup.m_path, "random_maps");
    strcpy(gpGame->sSetup.cFilename, "random_map_1.h3m");
    gpGame->numPlayers = 2;
    gpGame->numDeadPlayers = 0;
    gpGame->day = 5;
    mapExtra[47] = 3;
    Era::beginScenario(false);
    Era::store(Era::Mithril, 0, 42);
    char slot[] = "Quick";
    gpCurPlayer->resources[GOLD] = 8888;
    check(Era::saveGame(Era::Autosave), "quick_savings handles a day-five autosave");
    check(gpGame->SaveGame(slot, true, true, false, false) && completeSaveStream("Quick.GM1"),
          "write a profile game at compression level zero");
    gpCurPlayer->resources[GOLD] = 1234;
    message quick;
    quick.id = MESSAGE_KEY_DOWN;
    quick.codeX = 0x3f; // F5
    quick.qualifier = quick.mouseX = quick.mouseY = 0;
    check(Era::screenInput(Era::AdventureScreen, quick) && completeSaveStream("Quick.GM1"),
          "F5 replaces a complete profile game without requiring a rollover window");
    checkFailedSave();
    gpCurPlayer->resources[GOLD] = 2345;
    gpGame->is_tutorial = true;
    strcpy(suffix, ".TGM");
    check(gpGame->SaveGame(slot, true, true, true, false) && SavedGameExists(slot),
          "tutorial uses the profile's TGM slot");
    gpGame->is_tutorial = false;
    gpCurPlayer->resources[GOLD] = 3456;
    gpGame->sCampaign.CampaignFilename = "fixture.h3c";
    gpGame->sCampaign.set_scenario(2);
    gbInCampaign = true;
    strcpy(suffix, ".CGM");
    check(gpGame->SaveGame(slot, true, true, true, false) && SavedGameExists(slot),
          "campaign uses the profile's CGM slot");
    gpCurPlayer->resources[GOLD] = 4567;
    check(gpGame->SaveGame(longest.c_str(), true, true, true, false),
          "write a campaign save at the profile path limit");
    strcpy(suffix, ".GM1");
    reloadProfileSave("5_End.GM1", 8888, false);
    reloadProfileSave("Quick.GM1", 1234, false);
    if (Era::weekly())
        checkWoGSaveSequence();
    reloadProfileSave("Quick.CGM", 3456, true);
    reloadProfileSave("Quick.TGM", 2345, false);
    reloadProfileSave(longest.c_str(), 4567, true);

    Era::endScenario();
    for (i = 0; i < kNumHeroes; ++i)
        g_heroTraitsStorage[i].m_name = names[i];
    delete gpSearchArray;
    delete gpAdvManager;
    gpAdvManager = previousAdv;
    gpSearchArray = previousSearch;
    gpCurPlayer = previousPlayer;
    giCurPlayer = current;
    giCurPlayerBit = playerBit;
    giCurWatchPlayer = watch;
    giCurWatchPlayerBit = watchBit;
    bShowIt = show;
    gbGameOver = over;
    delete gpGame;
    delete[] mapExtra;
    gpGame = previous;
    mapExtra = previousExtra;
    giNumHumanPlayers = humans;
    gbInCampaign = campaign;
    MAP_WIDTH = width;
    MAP_HEIGHT = height;
}

static void checkProfileSlots(const std::string& vanilla, const std::string& modded, bool data)
{
    char before[MAX_PATH], after[MAX_PATH], path[MAX_PATH];
    GetCurrentDirectoryA(MAX_PATH, before);
    SetEnvironmentVariableA("H3ERA_PROFILE", "not-a-drive\\profile");
    check(!Era::setupProfile(), "reject relative profile");
    std::string tooLong = modded + "x";
    SetEnvironmentVariableA("H3ERA_PROFILE", tooLong.c_str());
    check(CreateDirectoryA(tooLong.c_str(), NULL) && !Era::setupProfile(),
          "reject existing profile too long for a save name");
    RemoveDirectoryA(tooLong.c_str());

    SetEnvironmentVariableA("H3ERA_PROFILE", vanilla.c_str());
    std::string lock = vanilla + "\\playing.lock";
    HANDLE other = CreateFileA(lock.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
    if (other != INVALID_HANDLE_VALUE)
        CloseHandle(other);
    check(other != INVALID_HANDLE_VALUE && !Era::setupProfile() && DeleteFileA(lock.c_str()),
          "another game keeps its profile lock");
    bool ok = Era::setupProfile();
    check(ok && !Era::profileConfig() && Era::preflightProfile(), "empty launcher profile skips adjacent era.cfg");
    if (!ok)
        return;
    check(GetFileAttributesA(lock.c_str()) != (DWORD)-1, "vanilla profile held while playing");
    Era::beginScenario(false);
    check(Era::maxHeroes() == 8 && Era::maxSkills() == 8, "vanilla launcher profile");
    Era::endScenario();
    check(!strcmp(Era::fileDirectory("maps"), "maps")
          && Era::fileDirectory("random_maps") == vanilla + "\\random_maps",
          "profile stores generated maps and reads the normal scenario folder");
    check(!Era::savePath(path, "..\\other.GM1") && !Era::savePath(path, "D:other.GM1")
          && !Era::savePath(path, ".") && !Era::savePath(path, ""),
          "save leaf stays inside the selected profile");

    checkAssetFolder(vanilla);

    // Exercise the file used by the save dialog, including the existence
    // check and an actual compressed header read through load(NULL).
    const std::string config = modded + "\\era.cfg";
    FILE* file = fopen(config.c_str(), "wt");
    check(file != NULL, "create a profile with spaces");
    if (!file)
        return;
    fprintf(file, "es_hero_limit 3\n%s", data ? wogPreset : "quick_savings\n");
    fclose(file);
    std::string withSlash = modded + "\\";
    SetEnvironmentVariableA("H3ERA_PROFILE", withSlash.c_str());
    ok = Era::setupProfile() && Era::profileConfig() && config == Era::profileConfig();
    check(ok, "open a 187-byte profile with trailing slash");
    if (!ok)
        return;
    check(GetFileAttributesA(lock.c_str()) == (DWORD)-1 &&
          GetFileAttributesA((modded + "\\playing.lock").c_str()) != (DWORD)-1,
          "changing profiles moves the game lock");
    HANDLE write = CreateFileA(config.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                               NULL, OPEN_EXISTING, 0, NULL);
    check(write == INVALID_HANDLE_VALUE, "running profile keeps its config stable");
    if (write != INVALID_HANDLE_VALUE)
        CloseHandle(write);
    check(Era::preflightProfile(), "startup loads and releases the checked profile");
    Era::beginScenario(true);
    check(Era::maxHeroes() == 3 && Era::maxSkills() == 8 && Era::weekly() == data,
          "DLL reads selected config and pack beside executable");
    Era::endScenario();
    check(get_available_disk_space() != 0, "query free space on the profile drive");

    highScoreManager scores;
    highScoreManager* originalScores = gpHighScoreManager;
    gpHighScoreManager = &scores;
    memset(scores.m_highScores, 0, sizeof(scores.m_highScores));
    scores.m_highScores[1][0].m_score = 278;
    WriteHighScores();
    gpHighScoreManager = originalScores;
    scores.m_highScores[1][0].m_score = 0;
    scores.Open(0);
    check(scores.m_highScores[1][0].m_score == 278, "read scores from selected profile");

    std::string longest(61, 'a');
    longest += ".CGM";
    check(Era::savePath(path, longest.c_str()) && strlen(path) == MAX_PATH - 1
          && !Era::savePath(path, (longest + "x").c_str()), "full-length campaign slot");
    char slot[] = "Quick";
    strcpy(suffix, ".GM1");
    strcpy(gpGame->sSetup.cFilename, "Quick.GM1");
    check(Era::savePath(path, gpGame->sSetup.cFilename)
          && modded + "\\Games\\Quick.GM1" == path, "Quick save under selected profile");
    createProfileSaves(longest);
    check(Era::savePath(path, longest.c_str()) && DeleteFileA(path),
          "remove a campaign save at the profile path limit");
    t_save_game_header loaded;
    check(SavedGameExists(slot) && loaded.load(NULL) == 0
          && loaded.m_mapHeader.Name == "Selected profile"
          && !strcmp(loaded.m_mapSetup.cFilename, "Quick.GM1")
          && !strcmp(loaded.m_mapSetup.m_path, "random_maps"),
          "save dialog sees header with portable map source");
    SetEnvironmentVariableA("H3ERA_PROFILE", vanilla.c_str());
    check(Era::setupProfile() && !SavedGameExists(slot) && loaded.load(NULL) == -1,
          "same slot invisible in another profile");
    scores.m_highScores[1][0].m_score = 0;
    scores.Open(0);
    check(scores.m_highScores[1][0].m_score == 0, "another profile keeps its own scores");
    GetCurrentDirectoryA(MAX_PATH, after);
    check(!strcmp(before, after), "save lookups preserve game directory on success and failure");

    file = fopen(config.c_str(), "wt");
    if (file) {
        fprintf(file, "unknown_era_script\n");
        fclose(file);
    }
    SetEnvironmentVariableA("H3ERA_PROFILE", modded.c_str());
    check(file && Era::setupProfile() && !Era::preflightProfile(),
          "invalid launcher modules fail before loading game assets");
}

static void checkUnarmedCombat()
{
    TestBattle context;
    advManager* previous = gpAdvManager;
    playerData* player = gpCurPlayer;
    const int current = giCurPlayer, visible = bShowIt;
    const int control = gbThisNetGotAdventureControl;
    gpAdvManager = new advManager;
    gbThisNetGotAdventureControl = 0;
    hero lead;
    lead.initialize(eHeroGem);
    armyGroup guards;
    check(Era::unarmedSpeed() == 3, "Unarmed heroes can enter a fight without troops");
    for (int side = 0; side < 2; ++side) {
        const int owner = side ? 5 : 0;
        gpCurPlayer = &gpGame->player[owner];
        giCurPlayer = owner;
        const THeroID selected = gpCurPlayer->currHero;
        const bool human = gpCurPlayer->isHuman;
        gpCurPlayer->currHero = eHeroNone;
        gpCurPlayer->isHuman = true;
        gpAdvManager->bCurHeroMobile = true;
        bShowIt = side;
        lead.playerOwner = owner;
        lead.heroArmy.Initialize();
        guards.Initialize();
        if (side == COMBAT_ATTACKER)
            lead.heroArmy.Add(eCreaturePikeman, 1, 0);
        else
            guards.Add(eCreaturePikeman, 1, 0);
        context.battle->SkeletonsCreated = 5;
        int result = gpAdvManager->DoCombat(type_point(2, 2, 0), &lead, &lead.heroArmy,
            -1, NULL, NULL, &guards, 123, false, false);
        check(result == (side == COMBAT_ATTACKER ? COMBAT_WINNER_LEFT : COMBAT_WINNER_RIGHT)
              && !context.battle->SkeletonsCreated && !gbInCombat,
              "Only the armed side wins without raising skeletons or entering combat");
        check(giCurPlayer == owner && gpCurPlayer == &gpGame->player[owner] && bShowIt == side,
              "An empty-army victory preserves player and map display state");
        gpCurPlayer->currHero = selected;
        gpCurPlayer->isHuman = human;
    }
    delete gpAdvManager;
    gpAdvManager = previous;
    gpCurPlayer = player;
    giCurPlayer = current;
    bShowIt = visible;
    gbThisNetGotAdventureControl = control;
}

static void checkProfiles(bool data)
{
    char temp[MAX_PATH], folder[MAX_PATH];
    DWORD length = GetTempPathA(MAX_PATH, temp);
    if (!length || length > 150 || !GetTempFileNameA(temp, "era", 0, folder)
        || !DeleteFileA(folder) || !CreateDirectoryA(folder, NULL)) {
        check(false, "temporary profile directory");
        return;
    }

    Era::endScenario();
    std::string vanilla = std::string(folder) + "\\Vanilla";
    std::string modded = std::string(folder) + "\\With scripts ";
    modded.append(187 - modded.size(), 'a');
    if (CreateDirectoryA(vanilla.c_str(), NULL) && CreateDirectoryA(modded.c_str(), NULL))
        checkProfileSlots(vanilla, modded, data);
    else
        check(false, "two different profiles");

    SetEnvironmentVariableA("H3ERA_PROFILE", NULL);
    char path[MAX_PATH];
    check(Era::setupProfile() && !Era::profileDirectory() &&
          Era::savePath(path, "Autosave.GM1") && !stricmp(path, "Games\\Autosave.GM1"),
          "manual layout restored");
    DeleteFileA((modded + "\\Games\\5_End.GM1").c_str());
    DeleteFileA((modded + "\\Games\\Quick.GM1").c_str());
    DeleteFileA((modded + "\\Games\\Quick.TGM").c_str());
    DeleteFileA((modded + "\\Games\\Quick.CGM").c_str());
    DeleteFileA((modded + "\\era.cfg").c_str());
    DeleteFileA((modded + "\\era.log").c_str());
    DeleteFileA((modded + "\\HiScore.dat").c_str());
    RemoveDirectoryA((modded + "\\Games").c_str());
    RemoveDirectoryA((modded + "\\random_maps").c_str());
    RemoveDirectoryA((vanilla + "\\Games").c_str());
    RemoveDirectoryA((vanilla + "\\random_maps").c_str());
    RemoveDirectoryA(modded.c_str());
    RemoveDirectoryA(vanilla.c_str());
    check(RemoveDirectoryA(folder) != FALSE, "profile files released");
}
