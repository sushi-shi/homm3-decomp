// Called from the game integration executable with an installed era.pack
// and a different manual era.cfg beside it.
#include "era_profile.h"
#include "bridge.h"
#include "remote.h"
#include "button.h"
#include "era_choice.h"
#include "era_start_options.h"
#include "expansion.h"
#include "era_options.h"
#include "era_curses.h"
#include "customcampaign.h"
#include "chronicle_data.h"
#include "hiscore.h"
#include "text.h"
#include "advmgr.h"
#include "misc.h"
#include "era_random.h"
#include "event_record.h"
#include "era_maps.h"
#include "smackmgr.h"
#include "resourcemanager_archive.h"
#include "lodfile.h"
#include "singleselectionwindow.h"

bool SavedGameExists(char* filename);
bool SaveValid(const char* filename);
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

static void checkLockedShortcut(Era::SaveKey key, const char* file)
{
    char path[MAX_PATH];
    HANDLE reader = Era::savePath(path, file)
        ? CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL)
        : INVALID_HANDLE_VALUE;
    if (reader == INVALID_HANDLE_VALUE) {
        check(false, "lock the shortcut slot against replacement");
        return;
    }
    const std::string previous = gpGame->cGameFilename;
    const int notices = chatMan.GetCount();
    Headless::silence();
    check(Era::saveGame(key) && !Headless::said.empty() && chatMan.GetCount() == notices &&
          previous == gpGame->cGameFilename, "A failed shortcut save shows the error without a success notice");
    CloseHandle(reader);
    check(completeSaveStream(file), "The locked shortcut slot remains readable");
    Headless::silence();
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
    checkLockedShortcut(Era::ShortcutF5, "Quick.GM1");
    const int today = gpGame->day;
    gpGame->day = 6;
    checkLockedShortcut(Era::ShortcutS, "6.GM1");
    gpGame->day = today;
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

static int optionSetting(const Era::ScriptChoice& choice, const char* name)
{
    const std::vector<Era::ScriptChoice::Line> lines = choice.scripts();
    for (unsigned i = 0; i < lines.size(); ++i)
        if (lines[i].script == name)
            return lines[i].setting;
    return -1;
}

static void checkWoGOptions(const std::string& folder)
{
    const std::vector<Era::ScriptHead>& heads = Era::scriptHeads();
    bool covered = !heads.empty();
    int rows[Era::OptionCount] = {0};
    int count = 0, visible = 0, policy = 0, axeRows = 0;
    for (int i = 0; i < Era::optionRowCount; ++i) {
        const Era::OptionRow& row = Era::optionRows[i];
        const int option = row.option;
        if (row.listed(rows[option])) {
            ++visible;
            policy += !row.editable() && option == 5 && rows[option] == 2;
            axeRows += row.editable() && option == 237 && row.page == 5 && row.group == 3;
        }
        if (rows[option]++ == 0) {
            bool found = false;
            for (unsigned j = 0; j < heads.size(); ++j)
                found = found || heads[j].names(option);
            covered = covered && found;
            ++count;
        }
    }
    check(covered && Era::optionRowCount == 314 && count == 299 && rows[5] == 4 &&
          rows[101] == 6 && rows[229] == 8, "every row in the eight WoG pages belongs to an installed script");

    Era::ScriptChoice choice, copy;
    check(visible == 311 && policy == 1 && axeRows == 1 && copy.parse("wog_artifact_bans 4194304\n") && copy.option(237),
          "the window shows one fixed map policy and the final setup line on the sixth tab");
    for (int legacy = 0; legacy < 4; ++legacy) {
        copy.setOption(5, legacy);
        copy.setOption(237, 1);
        const std::string binary(reinterpret_cast<const char*>(copy.options()), Era::OptionCount * sizeof(int));
        check(choice.importOptions(binary) && choice.option(5) == legacy && choice.option(237) &&
              (optionSetting(choice, "wog_artifact_bans") & 4194304),
              "the setup file keeps both the old map choice and the active axe ban");
        choice.restoreDefaults();
        check(choice.option(5) == legacy && !choice.option(237) && !(optionSetting(choice, "wog_artifact_bans") & 4194304),
              "Restore leaves the imported map policy intact and clears the editable axe ban");
    }
    check(copy.parse("wog_artifact_bans 786432\n") && copy.option(197) && copy.option(224),
          "the release bans the Vial and Armageddon's Blade");
    copy.setOption(197, 0);
    check(optionSetting(copy, "wog_artifact_bans") == 524288, "keep the Blade ban independently");
    copy.setOption(224, 0);
    check(optionSetting(copy, "wog_artifact_bans") == 0,
          "script 53 must still release both artifacts on a random map with no bans selected");
    check(choice.parse("") && choice.option(3) == 1 && choice.option(5) == 3 && choice.option(101) == 5 &&
          choice.option(144) == 0,
          "an empty profile has no commanders and no map rules");
    choice.updateControls();
    check(choice.option(144) == 2 && choice.option(196) == 2 && choice.disabled(229) && choice.scripts().empty(),
          "opening the window writes disabled states without enabling any module");
    choice.restoreDefaults();
    check(!choice.option(1) && !choice.option(2) && !choice.option(3) && !choice.option(4) &&
          choice.option(5) == 3 && choice.option(900) && !choice.option(736) && choice.option(144) == 2 &&
          optionSetting(choice, "es_battle_experience") == 0 && optionSetting(choice, "wog_commanders") == 1 &&
          optionSetting(choice, "wog_world") == 2015 && optionSetting(choice, "wog_map_rules") == 10485760 &&
          optionSetting(choice, "wog_artifact_bans") == 786432 && optionSetting(choice, "wog_skill_text") == 1,
          "the original defaults include inverted checkboxes, radio groups and zero-valued settings");
    check(copy.parse(choice.text()) && copy.text() == choice.text(), "all default options survive a save");
    copy.setOption(131, 1);
    copy.updateControls(131);
    check(!copy.disabled(144) && !copy.option(144) && optionSetting(copy, "wog_no_forts") == 0,
          "enabling a parent clears the disabled marker of its nested checkbox");
    copy.setOption(144, 1);
    copy.updateControls(144);
    check(optionSetting(copy, "wog_no_forts") == 1, "human and neutral towns alone lose forts");
    copy.setOption(2, 1);
    copy.setOption(3, 1);
    copy.setOption(20, 0);
    copy.setOption(229, 7);
    copy.setOption(900, 0);
    copy.updateControls();
    check(copy.disabled(229) && copy.option(229) == 7 && copy.option(10) == 2 && copy.option(6) == 2 &&
          copy.option(51) == 2 && !copy.disabled(253) && copy.option(134) == 2 && copy.option(200) == 2,
          "the original locks nested checkboxes but retains the old training level while disabled");
    copy.setOption(20, 1);
    copy.setOption(900, 1);
    copy.updateControls();
    check(!copy.option(229) && !copy.option(134) && !copy.option(200), "reopening the groups leaves the default marks");
    copy.setOption(135, 1);
    copy.setOption(136, 1);
    copy.updateControls(136);
    check(!copy.option(135) && copy.option(136), "the last monster week choice wins");
    copy.setOption(54, 1);
    copy.setOption(55, 1);
    copy.setOption(73, 1);
    copy.updateControls(73);
    check(!copy.option(54) && !copy.option(55) && copy.option(73), "the window selects one War Machines rule");
    copy.setOption(149, 0);
    copy.updateControls(149);
    check(!copy.option(36), "clearing Mithril display disables its upgrades");
    copy.setOption(36, 1);
    copy.updateControls(36);
    check(copy.option(149), "choosing Mithril upgrades restores the display");
    for (int source = 170; source <= 171; ++source) {
        copy.setOption(149, 0);
        copy.updateControls(149);
        copy.setOption(source, 1);
        copy.updateControls(source);
        check(copy.option(149), "enabling a fresh Mithril source shows the balance");
        copy.setOption(149, 0);
        copy.updateControls(149);
        copy.updateControls();
        check(copy.option(source) && !copy.option(149), "an explicit hidden balance survives reopening");
    }
    choice.setOption(1, 1);
    choice.setOption(5, 0);
    choice.setOption(6, 1);
    choice.setOption(253, 1);
    choice.setOption(51, 1);
    choice.setOption(196, 0);
    check(optionSetting(choice, "wog_options") == 3636 && optionSetting(choice, "wog_commanders") == 7 &&
          optionSetting(choice, "wog_enhanced_commanders") == 6 && optionSetting(choice, "wog_world") == 4063 &&
          copy.parse(choice.text()) && copy.option(5) == 0 && copy.option(196) == 0,
          "hiring, six slots, no stones and the independent WoGification radio group");
    choice.setOption(101, 1);
    choice.setOption(111, 1);
    check(optionSetting(choice, "wog_map_rules") == 27262977, "multi-bit rule choice keeps its separate flags");
    choice.setOption(101, 5);
    check(optionSetting(choice, "wog_map_rules") < 0 && copy.parse(choice.text()) && copy.option(111),
          "the disabled map rule group keeps inactive checkboxes");

    check(choice.parse("wog_ai_experience 7\nwog_ai_base 345\nwog_ai_multiplier 0\n"
                       "enhanced_henchmen\nwog_bank 0\nwog_karmic_battles 2\n"),
          "custom settings and modules without a script number");
    choice.setOption(229, 3);
    choice.setOption(171, 1);
    check(optionSetting(choice, "wog_ai_experience") == 3 && optionSetting(choice, "wog_ai_base") == 345 &&
          optionSetting(choice, "wog_ai_multiplier") == 0 && optionSetting(choice, "wog_mithril") == 4 &&
          optionSetting(choice, "enhanced_henchmen") >= 0 && optionSetting(choice, "wog_henchmen") < 0 &&
          optionSetting(choice, "wog_karmic_battles") == 2 && optionSetting(choice, "wog_bank") == 0,
          "editing a group keeps launcher-only settings, replacements and optional modules");
    choice.setOption(229, 0);
    check(optionSetting(choice, "wog_ai_experience") < 0 && copy.parse(choice.text()) &&
          !copy.option(229) && optionSetting(copy, "wog_ai_base") == 345 && optionSetting(copy, "wog_ai_multiplier") == 0 &&
          copy.parse("wog_ai_base 345\nwog_ai_garrison 5\nwog_ai_multiplier 0\nwog_human_multiplier 60\n") &&
          !copy.option(229), "difficulty-based training leaves the four custom rates dormant");
    copy.setOption(229, 7);
    check(optionSetting(copy, "wog_ai_experience") == 7 && optionSetting(copy, "wog_ai_base") == 345 &&
          optionSetting(copy, "wog_ai_garrison") == 5 && optionSetting(copy, "wog_ai_multiplier") == 0 &&
          optionSetting(copy, "wog_human_multiplier") == 60, "selecting Custom restores the launcher rates");
    check(!choice.parse("wog_bank nope\n") && !choice.parse("wog_bank 0 1\n") &&
          !choice.parse("wog_bank 1\nwog_bank 0\n") && !choice.parse("wog_bank 2147483648\n") &&
          !choice.parse("#option 1000 1\n") && !choice.parse("#option 5 1\n#option 5 2\n") &&
          !choice.parse(std::string("wog_bank\0", 9)) && !choice.parse(std::string(65537, 'x')),
          "a malformed script choice cannot silently become another choice");
    check(!choice.parse("#option 5 -1\n") && !choice.parse("#option 101 6\n") &&
          !choice.parse("#option 229 8\n") && !choice.parse("#option 144 3\n") &&
          !choice.parse("#option 900 2\n") && !choice.parse("wog_ai_experience 8\n") &&
          choice.parse("#option 38 2\n#option 144 2\n#option 773 2\n#option 999 -71\n") &&
          copy.parse(choice.text()) && copy.option(38) == 2 && copy.option(144) == 2 &&
          copy.option(773) == 2 && copy.disabled(38) && copy.disabled(773) && copy.option(999) == -71,
          "saved games check the same controls as setup files and preserve private slots");
    check(choice.parse("unavailable_mod 5\nwog_bank 1\n") && choice.removeUnknown().size() == 1 &&
          optionSetting(choice, "unavailable_mod") < 0 && optionSetting(choice, "wog_bank") == 1,
          "the missing-script question can remove only unavailable scripts");

    const std::string config = folder + "\\era.cfg", setup = folder + "\\options.dat";
    const std::string edited = "# Generated by the H3ERA launcher\nwog_week_of_monsters 7\n"
                               "es_hero_limit 6 # keep this\nwog_hero_bars 3\n";
    std::string original, error, text, data;
    if (!Era::readFile(config.c_str(), original) || !Era::replaceFile(config.c_str(), edited)) {
        check(false, "prepare the WoG options profile");
        return;
    }
    check(choice.load(error) && choice.option(20) && choice.option(732) && !choice.option(144),
          "launcher settings initialize WoG options before the first window opens");
    check(!choice.option(25) && !choice.option(179) && copy.load(error, true) && copy.option(25) && copy.option(179),
          "the startup script enables hero bars on the map and leaves the setup file unchanged");
    choice.updateControls();
    choice.setOption(40, 1);
    choice.setOption(5, 1);
    choice.setOption(736, 1);
    check(choice.save(error) && Era::readFile(config.c_str(), text) &&
          text == "# Generated by the H3ERA launcher\nwog_week_of_monsters 7\n"
                  "wog_first_money 1\nes_hero_limit 6 # keep this\nwog_hero_bars 3\n" &&
          Era::readFile(setup.c_str(), data) && data.size() == Era::OptionCount * 4 &&
          copy.load(error) && copy.option(5) == 1 && copy.option(736) && !copy.option(900) && copy.option(144) == 2,
          "accept inserts a script in ERA order and stores even dormant choices in options.dat");
    check(!copy.option(25) && !copy.option(179) && copy.load(error, true) && copy.option(25) && copy.option(179) &&
          copy.load(error) && !copy.option(25) && !copy.option(179),
          "an existing options.dat does not prevent the startup script from enabling hero bars");
    const std::string blocked = setup + ".new";
    std::string restored;
    choice.setOption(40, 0);
    check(CreateDirectoryA(blocked.c_str(), NULL) && !choice.save(error) &&
          Era::readFile(config.c_str(), restored) && restored == text && RemoveDirectoryA(blocked.c_str()),
          "a failed write of options.dat restores the preceding era.cfg");
    check(Era::replaceFile(config.c_str(), edited) && copy.load(error) && !copy.option(40) &&
          copy.option(5) == 1 && copy.option(736), "an external edit changes only the affected controls");
    const int invalid = 8;
    if (data.size() == Era::OptionCount * 4)
        data.replace(229 * 4, 4, reinterpret_cast<const char*>(&invalid), 4);
    check(!copy.importOptions(data) && !copy.importOptions("short") && copy.option(229) == 0,
          "an invalid options file leaves the current controls intact");
    check(Era::replaceFile(config.c_str(), original) && DeleteFileA(setup.c_str()), "restore the test profile");
}

static void checkGarrisonMenu(const std::string& folder)
{
    const std::string ini = folder + "\\wog.ini";
    const char section[] = "Select_Garissons_Density";
    Headless::silence();
    check(Era::beginScenario(true, "wog_garrisons\n"), "open the garrison choice without an explicit density");
    Era::askGarrisons();
    check(Era::moduleSetting("wog_garrisons") == 0, "a clean profile marks no garrisons");
    check(WritePrivateProfileStringA(section, "launcher", NULL, ini.c_str()) &&
          WritePrivateProfileStringA(section, "value", "3", ini.c_str()), "prepare an original garrison choice");
    Era::askGarrisons();
    check(Era::moduleSetting("wog_garrisons") == 3, "the density from an original wog.ini is marked");
    check(Era::beginScenario(true, "wog_garrisons 2\n"), "set a different density in the launcher");
    Era::askGarrisons();
    check(Era::moduleSetting("wog_garrisons") == 2, "a launcher change takes precedence over the last answer");
    Headless::answers.push_back(2);
    Era::askGarrisons();
    check(Era::beginScenario(true, "wog_garrisons 2\n"), "open the same profile again");
    Era::askGarrisons();
    check(Era::moduleSetting("wog_garrisons") == 1, "an unchanged launcher remembers the player's choice");
    Era::endScenario();
    check(DeleteFileA(ini.c_str()), "remove the temporary garrison answers");
    Headless::silence();
}

static void checkTrainingMenu(const std::string& folder)
{
    const std::string config = folder + "\\era.cfg", ini = folder + "\\wog.ini";
    const std::string custom = "wog_ai_experience 7\nes_battle_experience 0\nwog_ai_base ";
    std::string original;
    if (!Era::readFile(config.c_str(), original) || !Era::replaceFile(config.c_str(), custom + "345\n")) {
        check(false, "prepare the custom experience profile");
        return;
    }
    const int difficulty = gpGame->sSetup.difficulty;
    gpGame->sSetup.difficulty = 3;
    Headless::silence();
    const bool opened = Era::beginScenario(true, "es_battle_experience 0\nwog_ai_experience 0\n");
    Era::TrainingPolicy policy;
    Era::trainingRates(policy);
    check(opened && policy.army == 400 && policy.garrison == 75 &&
          policy.base == 300, "option 229 set to zero keeps the map difficulty rates");
    check(Era::beginScenario(true, "es_battle_experience 0\nwog_ai_experience 7\nwog_ai_multiplier 170\n"
                                  "wog_ai_garrison 24\nwog_ai_base 12\nwog_human_multiplier 160\n"),
          "restore all four custom training settings from a saved script list");
    Era::TrainingPolicy all;
    Era::trainingRates(all);
    check(all.army == 170 && all.garrison == 24 && all.base == 12 && all.human == 160,
          "custom training settings restore independently before any menu answers");
    check(Era::beginScenario(false), "custom experience profile starts");
    Era::trainingRates(policy);
    check(policy.army == 400 && policy.garrison == 75 && policy.base == 345 && policy.human == 100,
          "the launcher overrides individual difficulty defaults");
    Era::TrainingMenu menu = { { 400, 75, 345, 100 }, 2 };
    Era::TrainingMenuResult view;
    memset(&view, 0, sizeof(view));
    check(Era::emit(menu, view) && view.box.kind == Era::BoxRadio && view.box.start == 2 && view.box.count == 5 &&
          strstr(view.box.rows[0], "400%") && strstr(view.box.rows[1], "x75") && strstr(view.box.rows[2], "+345") &&
          strstr(view.box.rows[3], "100%") && strstr(view.title, "10000"), "the custom menu marks the last rate");
    check(WritePrivateProfileStringA("Common", "1", "475", ini.c_str()) &&
          WritePrivateProfileStringA("Common", "3", "444", ini.c_str()), "prepare original UN:N5 settings");
    Era::chooseTrainingRates();
    Era::trainingRates(policy);
    check(policy.army == 475 && policy.base == 345,
          "the original numeric keys apply except where the launcher supplied a setting");
    const int picks[] = {1, 1, 1, 2, 3, 4, 5};
    for (unsigned i = 0; i < sizeof(picks) / sizeof(picks[0]); ++i)
        Headless::answers.push_back(picks[i]);
    Headless::lines.push_back(Headless::TypedLine("-1"));
    Headless::lines.push_back(Headless::TypedLine("10001"));
    Headless::lines.push_back(Headless::TypedLine("0"));
    Headless::lines.push_back(Headless::TypedLine("10000"));
    Headless::lines.push_back(Headless::TypedLine("", false));
    Headless::lines.push_back(Headless::TypedLine("150", false));
    Era::chooseTrainingRates();
    Era::trainingRates(policy);
    check(Headless::lines.empty() && Headless::answers.empty() && Headless::heard("Value Not in Allowed Range") &&
          policy.army == 0 && policy.garrison == 10000 && policy.base == 345 && policy.human == 150,
          "custom rates reject values out of range and read nonempty text after Esc");
    check(GetPrivateProfileIntA("Common", "1", -1, ini.c_str()) == 0 &&
          GetPrivateProfileIntA("Common", "2", -1, ini.c_str()) == 10000 &&
          GetPrivateProfileIntA("Common", "3", -1, ini.c_str()) == 345 &&
          GetPrivateProfileIntA("Common", "4", -1, ini.c_str()) == 150,
          "both AI and human rates are readable by the original UN:N6");
    const std::string save = folder + "\\rates.gz";
    {
        TGzFile file(save.c_str(), "wb6");
        check(Era::saveState(&file), "save custom rates");
    }
    Era::clearState();
    Era::trainingRates(policy);
    check(policy.army == 400, "old saves without rate fields keep the launcher defaults");
    {
        TGzFile file(save.c_str(), "rb");
        const bool restored = Era::loadState(&file);
        Era::trainingRates(policy);
        check(restored && policy.army == 0 && policy.human == 150,
              "the saved map keeps both a zero and a positive rate");
    }
    check(Era::replaceFile(config.c_str(), custom + "250\n") && Era::beginScenario(false),
          "a new map reads changed launcher rates");
    Headless::silence();
    Era::chooseTrainingRates();
    Era::trainingRates(policy);
    check(policy.army == 0 && policy.garrison == 10000 && policy.base == 250 && policy.human == 150,
          "the next map recalls the previous answers except the changed setting");
    Era::endScenario();
    gpGame->sSetup.difficulty = difficulty;
    check(Era::replaceFile(config.c_str(), original) && DeleteFileA(ini.c_str()) && DeleteFileA(save.c_str()),
          "remove custom rates from the temporary profile");
    Headless::silence();
}

static bool readScriptList(const std::string& path, const std::string& body, unsigned size, std::string& result)
{
    {
        TGzFile file(path.c_str(), "wb6");
        if (file.write(&size, sizeof(size)) != sizeof(size) ||
            (!body.empty() && file.write(body.data(), body.size()) != body.size()))
            return false;
    }
    TGzFile file(path.c_str(), "rb");
    return Era::loadChoice(&file, result);
}

// The engine's settings invert options 1, 2 and 4. ERA supplies its own
// WoGification policy without changing the hero window's two cups.
static void checkEngineOptions()
{
    check(Era::beginScenario(true, "wog_options 4481\n"), "load the opposite of every WoG engine default");
    const Era::EngineOptionsResult& flags = Era::engine();
    const int heldBars = Era::read(Era::Mithril, 0);
    const i32 heldGold = gpGame->player[0].resources[GOLD];
    Era::cheatResources(0);
    check(Era::read(Era::Mithril, 0) == heldBars && gpGame->player[0].resources[GOLD] == heldGold,
          "option 903 blocks the resource cheat including Mithril");
    check(flags.normalDwellings && flags.gatherCreatures && flags.gatherGuards && Era::cheatsDisabled() &&
          !flags.towers && !flags.leaveTroops && !flags.leaveArtifacts && !flags.rejoin &&
          !flags.demolition && !flags.centaurs && !flags.everyMap,
          "the engine takes all eleven flags from the selected script");
    Era::ScriptChoice current;
    check(current.loadCurrent() && current.option(0) && current.option(1) && current.option(2) &&
          current.option(4) && current.option(5) == 2 && current.option(7) && current.option(8) &&
          !current.option(9) && !current.option(10) && !current.option(902) && current.option(903),
          "the displayed flags honor the three inverse checkboxes and the running WoGification policy");
    const std::string saved = Era::presentChoice();
    check(Era::beginScenario(true, "wog_options\n"), "load the default engine options");
    const Era::EngineOptionsResult& defaults = Era::engine();
    check(!defaults.normalDwellings && !defaults.gatherCreatures && !defaults.gatherGuards &&
          !Era::cheatsDisabled() && defaults.towers && defaults.leaveTroops && defaults.leaveArtifacts &&
          defaults.rejoin && defaults.demolition && defaults.centaurs && defaults.everyMap,
          "the default script restores the full set of original flags");
    check(Era::beginScenario(true, saved) && !Era::engine().everyMap && current.loadCurrent() &&
          current.option(5) == 2 && Era::scenarioOption(5) == 3 && Era::cheatsDisabled(),
          "restoring a profile keeps option 5 separate from the running WoGification policy");
    hero guest;
    guest.initialize(eHeroRion);
    guest.heroArmy.Initialize();
    guest.heroArmy.Add(eCreatureEmissaryOfLore, 1, 0);
    check(Era::cupFrame(&guest, Era::GodCup) == 3 && Era::cupFrame(&guest, Era::CurseCup) == 5,
          "ERA keeps both cups on the hero screen even with option 5 off");
}

static void checkCurrentOptions()
{
    const bool campaign = gbInCampaign;
    char oldPath[sizeof(gpGame->sSetup.m_path)];
    memcpy(oldPath, gpGame->sSetup.m_path, sizeof(oldPath));
    gbInCampaign = false;
    strcpy(gpGame->sSetup.m_path, "maps");
    // The six switches changed by the startup scripts on the spar
    // and route maps. Third Class disables the Custom Primary script.
    const std::string profile = "wog_obelisk_runes\nwog_bank 1\nwog_hourglass\nes_leprechaun_bank\n"
                                "wog_neutral_town\nwog_conflux_growth\n"
                                "wog_henchmen\nenhanced_henchmen\nwog_hidden_skills\nsecondary_skills_scrolling\n"
                                "wog_resistance_ii\nes_enhanced_resistance\nwog_sorcery_ii\nes_critical_sorcery\n"
                                "es_balanced_army\nwog_rebalanced_factions 4\nes_tyrant\nes_third_class\nes_custom_primary\n";
    check(Era::beginScenario(true, profile), "open a map with competing WoG and ERA options");
    const std::string saved = Era::presentChoice();
    Era::ScriptChoice current, selected;
    check(current.loadCurrent() && current.option(5) == 2 && !current.option(43) && !current.option(105) &&
          !current.option(106) && !current.option(764) && !current.option(770) && !current.option(881) &&
          current.option(199) && current.option(724) && current.option(733),
          "the running map shows the effective bank, obelisk, Hourglass, army, Tyrant and skill choices");
    check(!current.option(210) && !current.option(213) && current.option(777) && current.option(789) &&
          Era::scenarioOption(210) && Era::scenarioOption(213), "the ERA skills supersede the corresponding WoG skills");
    check(current.option(238) && current.option(234) && !Era::scenarioOption(238) && !Era::scenarioOption(234),
          "the option window bans Commander artifacts and banners on maps without either mechanic");
    check(current.option(49) && !current.option(182) && Era::scenarioOption(182),
          "replacement Henchmen keep their shared checkbox while scrolling supersedes hidden skills");
    check(current.option(67) && !current.option(189) && Era::scenarioOption(189),
          "Neutral Town disables Reduced Conflux Growth for the running map only");
    Era::store(Era::RuneSpell, MAX_OBELISKS_ON_MAP - 1, 3);
    Era::store(Era::AsmodeusHero, 0, eHeroXeron + 1);
    Era::store(Era::TyrantPlayer, 0, 7);
    strcpy(gpGame->sSetup.m_path, "random_maps");
    check(current.loadCurrent() && current.option(43) && current.option(106) && current.option(770) &&
          current.option(764) && !current.option(199),
          "a generated map keeps its assigned rune, Hourglass and Tyrant, and selects ERA's starting armies");
    gbInCampaign = campaign;
    memcpy(gpGame->sSetup.m_path, oldPath, sizeof(oldPath));
    check(Era::presentChoice() == saved && selected.parse(saved) && selected.option(5) == 3 && selected.option(43) &&
          selected.option(105) && selected.option(106) && selected.option(199) && selected.option(764) &&
          selected.option(770) && selected.option(881),
          "inspecting either map keeps the full profile choices for save and reload");
}

// An explicit empty ERA selection still installs engine rules, whereas a
// Complete profile must have no dispatch table at all.
static bool onlyEngineListeners(bool plugins)
{
    if (Era::plugins() != plugins)
        return false;
    for (int id = 0; id < Era::eventCount; ++id) {
        const Era::Event event = Era::Event(id);
        Era::Listener who;
        bool more = Era::firstListener(event, who);
        if (more != Era::handles(event))
            return false;
        while (more) {
            if (!plugins || !Era::activeListener(who))
                return false;
            const unsigned count = sizeof(Era::builtinNames) / sizeof(Era::builtinNames[0]);
            unsigned index = 0;
            while (index < count && strcmp(who.module, Era::builtinNames[index]))
                ++index;
            if (index == count)
                return false;
            more = Era::nextListener(who);
        }
        if (Era::activeListener(who))
            return false;
    }
    return true;
}

static void checkSavedChoices(const std::string& folder)
{
    const std::string path = folder + "\\choice.gz";
    const eNetGameType previous = iMPNetProtocol;
    iMPNetProtocol = MP_HOTSEAT;
    Era::changeModuleSetting("es_hero_limit", 5);
    {
        TGzFile file(path.c_str(), "wb6");
        check(Era::saveChoice(&file), "write the hot seat map's current settings");
    }
    std::string saved;
    {
        TGzFile file(path.c_str(), "rb");
        check(Era::loadChoice(&file, saved) && saved.find("es_hero_limit 5\n") != std::string::npos &&
              Era::beginScenario(true, saved) && Era::maxHeroes() == 5 && Era::weekly(),
              "hot seat keeps setting changes made after the map began");
    }
    iMPNetProtocol = previous;
    Headless::silence();
    Headless::allowReports = true;
    gbRemoteOn = 1;
    {
        TGzFile file(path.c_str(), "rb");
        check(Era::loadChoice(&file, saved) && saved.empty(), "network transfers consume and discard the script list");
    }
    gbRemoteOn = 0;
    check(readScriptList(path, "", 0, saved) && saved.empty(), "a wide map with no ERA runtime has an empty list");
    check(!readScriptList(path, "", 65537, saved) && !readScriptList(path, "cut", 10, saved) &&
          !readScriptList(path, std::string("ab\0cd", 5), 5, saved) &&
          !readScriptList(path, "wog_bank x", 10, saved) && !Era::loadRefused(),
          "oversized, truncated and malformed script lists fail before starting a scenario");
    const std::string unavailable = "es_hero_limit 4\nfuture_script 1\n";
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(!readScriptList(path, unavailable, unavailable.size(), saved) && Era::loadRefused() && !Era::loadRefused() &&
          Headless::heard("future_script"), "declining a missing module is distinct from file damage");
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(readScriptList(path, unavailable, unavailable.size(), saved) &&
          saved.find("future_script") == std::string::npos && saved.find("es_hero_limit 4\n") != std::string::npos,
          "continuing without a missing module keeps the installed ones");
    Headless::allowReports = false;
    Headless::silence();
    Era::ScriptChoice display;
    NewmapCell pile;
    pile.type = RESOURCE;
    pile.objectIndex = 7;
    pile.object_type_index = -1;
    pile.extraInfo = 0;
    pile.custom_resource_info.qty = 3;
    double weights[NUM_RESOURCES] = {0};
    weights[GOLD] = 2;
    weights[SULFUR] = 5;
    check(Era::beginScenario(true, "wog_mithril 1\n") && Era::mithrilValue()==500 &&
          Era::mithrilWorth(&pile,weights,-110)==2890,
          "three bars are worth five days of income less the cost of the guards");
    check(Era::beginScenario(true, "wog_mithril 4\n#option 5 3\n#option 171 1\n") &&
          Era::hasMithril() && !Era::mithrilEnhancements() && !Era::scenarioOption(149) &&
          !Era::mithrilValue() && Era::mithrilWorth(&pile,weights,-110)==-110 &&
          !Era::mithrilInfo(0) && display.loadCurrent() &&
          !display.option(149),
          "Mithril at mills can be enabled without the Kingdom Overview balance");
    check(Era::beginScenario(true, "wog_mithril 2\n#option 5 3\n#option 170 1\n") &&
          Era::hasMithril() && !Era::mithrilEnhancements() && !Era::mithrilInfo(0) && !Era::mithrilValue() &&
          display.loadCurrent() && !display.option(149) && !Era::scenarioOption(149),
          "saved pile-only games show the actual hidden balance preference");
    check(Era::beginScenario(true, "wog_mithril 0\n") && Era::scenarioOption(149) &&
          Era::hasMithril() && !Era::mithrilEnhancements() && !Era::mithrilValue(),
          "the launcher can enable the balance alone");
    checkEngineOptions();
    checkCurrentOptions();
    check(Era::beginScenario(true, "#option 5 0\n") && Era::running() && Era::maxHeroes() == 8 &&
          Era::presentChoice() == "#option 5 0\n", "a script-free ERA choice never falls back to the profile on disk");
    check(onlyEngineListeners(true), "an empty ERA choice subscribes only the installed engine rules");
    check(!Era::mithrilValue() && Era::mithrilWorth(&pile,weights,0)==6,
          "the script-free pile uses the expected replacement resource and no old income");
    check(DeleteFileA(path.c_str()), "remove the temporary script list");
}

static void reloadProfileSave(const char* filename, int gold, const char* campaign, int day = 5)
{
    check(completeSaveStream(filename), "profile save has a continuous gzip checksum");
    gpGame->player[0].resources[GOLD] = 0;
    gpGame->day = 1;
    mapExtra[47] = 0;
    Era::clearState();
    check(gpGame->LoadGame(filename, 0, 0) && gbInCampaign == (campaign != NULL)
          && (!campaign || (gpGame->sCampaign.CampaignFilename == campaign
                            && gpGame->sCampaign.get_scenario_id() == 2))
          && gpGame->day == day && mapExtra[47] == 3 && gpCurPlayer == &gpGame->player[0]
          && gpCurPlayer->resources[GOLD] == gold && Era::generatedMap() == !campaign
          && Era::maxHeroes() == 3 && Era::read(Era::Mithril, 0) == 42, filename);
    if (campaign && !strcmp(campaign, ChronicleChecks::chapters[0].file) &&
        modFile("WoG", "campaigns_data.pac")) {
        const THeroTraits& traits = akHeroTraits[ChronicleChecks::chapters[0].hero];
        check(!strcmp(traits.m_small_portrait_name, "TarnumWS.pcx") &&
              !strcmp(traits.m_large_portrait_name, "TarnumWL.pcx"),
              "a campaign save applies its embedded Chronicles rule after loading the header");
    }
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
        Era::store(Era::CofferSeed, tile*10, value);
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
            printf("turn %d/%d marker %u/%d gold %d/%d campaign %d active %d\n",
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
            Era::read(Era::Coffer,tile) != coffer || Era::read(Era::CofferSeed,tile*10) != value)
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

static int savedVersion(const char* slot)
{
    char path[MAX_PATH], id[8];
    int version = -1;
    if (Era::savePath(path, slot)) {
        TGzFile file(path, "rb");
        if (file.read(id, sizeof(id)) != sizeof(id) || file.read(&version, sizeof(version)) != sizeof(version))
            version = -1;
    }
    return version;
}

// "Extended Object Limits.era": more signs, mines, garrisons and boats than one byte counts.
//
//     each has at most    version    a count
//     255                 42         1 byte, as before
//     more                43         4 bytes
//     with scripts        43         4 bytes
static void checkLargePools()
{
    static const struct { int signs, mines, garrisons, boats; } maps[] = {
        { 255, 255, 255, 255 }, { 256, 3, 2, 1 }, { 1, 300, 2, 3 }, { 1, 2, 700, 3 }, { 1, 2, 3, 400 }
    };
    for (int i = 0; i < 5; ++i) {
        const int signs = maps[i].signs, mines = maps[i].mines, garrisons = maps[i].garrisons, boats = maps[i].boats;
        game& g = *gpGame;
        g.signPool.assign(signs, Sign());
        g.signPool[signs - 1].hasText = 1;
        g.signPool[signs - 1].signText = "the last sign";
        mine pit;
        pit.mapX = pit.mapY = pit.mapZ = 0;
        g.minePool.assign(mines, pit);
        g.minePool[mines - 1].mapX = 21;
        garrison post;
        post.playerOwner = NO_PLAYER;
        post.garrisonArmy.Initialize();
        post.m_removableTroops = 1;
        post.mapX = post.mapY = post.mapZ = 0;
        g.garrisonPool.assign(garrisons, post);
        g.garrisonPool[garrisons - 1].mapX = 22;
        boat ship;
        ship.initialize();
        ship.allocated = 1;
        ship.type = ship.facing = 0;
        ship.playerOwner = NO_PLAYER;
        ship.occupying_hero = eHeroNone;
        ship.occupied = 0;
        g.boatPool.assign(boats, ship);
        int j;
        for (j = 0; j < boats; ++j)
            g.boatPool[j].id = j;
        g.boatPool[boats - 1].mapX = 23;

        // The dwelling count already has two bytes. Its high bit is part of the count.
        const int dwellings = i == 4 ? 65535 : 1;
        generator home;
        home.guards.Initialize();
        home.mapX = home.mapY = home.mapZ = 0;
        home.genClass = CREATURE_GENERATOR_1;
        home.genType = 0;
        home.type[0] = eCreaturePikeman;
        g.generatorPool.assign(dwellings, home);
        g.generatorPool.back().population[0] = 233;

        // The last regular kind and the first and last extra kinds go through
        // different tables in one save. All three are on the same row.
        static const int colors[] = { 7, 8, SHRT_MAX };
        if (i == 4) {
            for (j = 0; j < 3; ++j) {
                const type_point at(26 + j, 30, 0);
                NewmapCell* cell = g.get_cell(at);
                cell->type = LITH_TWOWAY;
                cell->objectIndex = colors[j];
                cell->is_trigger = 1;
                cell->extraInfo = g.addLith(colors[j], at);
            }
        }
        const int version = i || Era::running() ? SAVE_FORMAT_WIDE_POOLS : 42;
        bool good = g.SaveGame("Large.GM1", true, true, false, false) && completeSaveStream("Large.GM1") &&
            savedVersion("Large.GM1") == version;
        {
            TGzFile file("boat-test.gz", "wb6");
            type_record_hide_boat(&g.boatPool[boats - 1], true, eHeroNone).save(&file);
        }
        g.signPool.clear();
        g.minePool.clear();
        g.garrisonPool.clear();
        g.boatPool.clear();
        g.generatorPool.clear();
        if (i == 4) {
            Era::clearLiths();
            g.addLith(7, type_point(29, 30, 0));
        }
        good = good && g.LoadGame("Large.GM1", 0, 0) &&
            g.generatorPool.size() == dwellings && g.generatorPool.back().population[0] == 233 &&
            g.signPool.size() == signs && g.signPool[signs - 1].signText == "the last sign" &&
            g.minePool.size() == mines && g.minePool[mines - 1].mapX == 21 &&
            g.garrisonPool.size() == garrisons && g.garrisonPool[garrisons - 1].mapX == 22 &&
            g.boatPool.size() == boats && g.boatPool[boats - 1].mapX == 23;
        for (j = 0; j < boats && good; ++j)
            good = g.boatPool[j].id == j;
        char text[96];
        sprintf(text, "%d signs, %d mines, %d garrisons, %d boats and %d dwellings in a saved game",
                signs, mines, garrisons, boats, dwellings);
        check(good, text);
        if (i == 4) {
            bool restored = good;
            for (j = 0; j < 3 && restored; ++j) {
                const type_point at(26 + j, 30, 0);
                const NewmapCell* cell = g.get_cell(at);
                const std::vector<type_point>& exits = g.get_liths(colors[j]);
                restored = exits.size() == 1 && exits[0] == at && cell->type == LITH_TWOWAY &&
                    cell->objectIndex == colors[j] && cell->extraInfo == 0;
            }
            check(restored, "a save restores two-way monoliths of kinds 7, 8 and 32767 with their squares");
        }
        if (good) {
            TGzFile file("boat-test.gz", "rb");
            type_record_hide_boat* record = static_cast<type_record_hide_boat*>(type_record_hide_boat::create());
            sprintf(text, "a recorded move finds boat %d", boats - 1);
            check(record->load(&file, version) && record->currentBoat() == &g.boatPool[boats - 1], text);
            delete record;
        }
    }
    char path[MAX_PATH];
    if (Era::savePath(path, "Large.GM1"))
        DeleteFileA(path);
}

static void checkUnscriptedWideSave(const std::string& vanilla)
{
    const std::string modded = Era::profileDirectory();
    const std::string scripted = vanilla + "\\Games\\Quick.GM1";
    const std::string source = vanilla + "\\Games\\Wide.GM1";
    const std::string target = modded + "\\Games\\Wide.GM1";
    Era::endScenario();
    Era::clearState();
    SetEnvironmentVariableA("H3ERA_PROFILE", vanilla.c_str());
    const bool ready = Era::setupProfile() && !Era::installed();
    check(ready, "switch to a profile without the runtime for a wide save");
    if (ready) {
        t_save_game_header header;
        strcpy(gpGame->sSetup.cFilename, "Quick.GM1");
        check(CopyFileA((modded + "\\Games\\Quick.GM1").c_str(), scripted.c_str(), TRUE) &&
              header.load(NULL) == -1, "the vanilla browser still excludes saves that need scripts");
        DeleteFileA(scripted.c_str());

        char slot[] = "Wide.GM1";
        strcpy(gpGame->sSetup.cFilename, slot);
        gpGame->signPool.assign(256, Sign());
        gpGame->signPool.back().hasText = 1;
        gpGame->signPool.back().signText = "without scripts";
        check(gpGame->SaveGame(slot, true, true, true, false) && savedVersion(slot) == SAVE_FORMAT_WIDE_POOLS &&
              header.load(NULL) == 0, "the vanilla browser includes its own wide save");
        gpGame->signPool.clear();
        check(gpGame->LoadGame(slot, 0, 0) && !Era::running() && gpGame->signPool.size() == 256 &&
              gpGame->signPool.back().signText == "without scripts", "a wide save reopens without the runtime");
    }
    SetEnvironmentVariableA("H3ERA_PROFILE", modded.c_str());
    check(Era::setupProfile() && Era::beginScenario(false) && Era::maxHeroes() == 6 &&
          MoveFileA(source.c_str(), target.c_str()) && gpGame->LoadGame("Wide.GM1", 0, 0) &&
          !Era::running() && Era::maxHeroes() == 8 && gpGame->signPool.size() == 256,
          "a zero-length script list keeps a wide save unmodded in a scripted profile");
    const int oldSeed = lastSeed();
    SRand(2306);
    check(Random(1, 1000) == 570, "a wide save with scripts off keeps Complete rolls in a scripted profile");
    check(!Era::profilePatches(), "a plain save keeps Complete screen transitions");
    Era::endScenario();
    check(Era::profilePatches(), "returning to the modded menu disables fades again");
    SRand(2306);
    check(Random(1, 1000) == 732, "the menu resumes the selected profile stream after a plain save");
    SRand(oldSeed);
    DeleteFileA(source.c_str());
    DeleteFileA(target.c_str());
}

// 73 wog, lines 181-193. Only option 36 adds a loan for the eighth
// resource, regardless of the current balance.
static void checkMithrilLoan(bool offered)
{
    const int local = giThisGamePos;
    giThisGamePos = 0;
    gpGame->townPool.resize(gpGame->townPool.size() + 1);
    town& market = gpGame->townPool.back();
    market.id = int(gpGame->townPool.size()) - 1;
    market.playerOwner = 0;
    market.townType = eTownCastle;
    market.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[MARKETPLACE_ID]);
    Headless::silence();
    char incomeHint[120];
    check(Era::townRemark(incomeHint, sizeof(incomeHint), Era::IncomeRemark, market.playerOwner) &&
          strstr(incomeHint, "or Borrow Money or Resources") != NULL,
          "the market offers loans with or without the eighth resource");
    if (offered)
        Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(Era::mithrilInfo(0) && Headless::answers.empty() &&
          Headless::heard(offered ? "1 sparkling bar" : "0 sparkling bar") &&
          Headless::heard("Do you wish to see what you can spend it on") == offered,
          "Kingdom Overview shows the balance and only offers prices with option 36");
    Headless::answers.push_back(1);
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_1 + 7);
    if (offered) {
        Headless::lines.push_back(Headless::TypedLine("6"));
        Headless::lines.push_back(Headless::TypedLine("5"));
    }
    const int held = Era::read(Era::Mithril, 0);
    Era::office(market);
    gpGame->townPool.pop_back();
    check(Headless::answers.empty() && Headless::lines.empty() &&
          Headless::heard("Please choose your desired Resource type") &&
          Headless::heard("current maximum of Mithril") == offered &&
          Era::read(Era::LoanResource, 0) == (offered ? 8 : 0) &&
          Era::read(Era::LoanDebt, 0) == (offered ? 6 : 0) &&
          Era::read(Era::Mithril, 0) == held + (offered ? 5 : 0),
          "only option 36 offers the Mithril loan and accepts five bars after refusing six");
    Headless::silence();
    giThisGamePos = local;
}

// Spend four of the six bars from Sunday's income and the bank.
static void checkMithrilUniversity(hero* who)
{
    NewmapCell campus;
    campus.type = UNIVERSITY;
    campus.is_trigger = true;
    campus.objectIndex = 0;
    campus.object_type_index = 0;
    campus.university_info.index = gpGame->university_pool.size();
    type_university school = {{eSecSkillLuck, eSecSkillNavigation, eSecSkillEstates, eSecSkillPathfinding}};
    gpGame->university_pool.push_back(school);
    who->mapX = who->mapY = 1;
    who->mapZ = 0;
    who->SSLevel[eSecSkillLuck] = who->SSLevel[eSecSkillNavigation] = eMasteryBasic;
    const type_point at(2, 1, 0);
    check(Era::enhance(&campus, at, 0, false) && Era::read(Era::Mithril, 0) == 2,
          "a nearby hero buys advanced lessons at the university");
    const std::string oldText = gText;
    strcpy(gText, "University");
    Era::enhancedHint(&campus, false);
    check(!strcmp(gText, "Upgraded University"), "the map identifies the upgraded university");
    strcpy(gText, oldText.c_str());
    i32& gold = gpGame->player[0].resources[GOLD];
    gold = 2999;
    Era::advancedStudy(&campus, who, true);
    check(gold == 2999 && Headless::heard("which you currently lack"),
          "advanced lessons require the full fee");
    gold = 3000;
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_2);
    Era::advancedStudy(&campus, who, true);
    check(Headless::answers.empty() && !gold && who->SSLevel[eSecSkillLuck] == eMasteryBasic &&
          who->SSLevel[eSecSkillNavigation] == eMasteryAdvanced,
          "the second lesson costs 3000 gold and advances only Navigation");
    gpGame->university_pool.pop_back();
    Headless::silence();
}

// The Conflux upgrades all four creatures at once. A negative balance
// loaded from a previous game stays with its owner on Monday and at the bank.
static void checkConfluxTransfer()
{
    NewmapCell gate;
    gate.type = CREATURE_GENERATOR_4;
    gate.is_trigger = true;
    gate.objectIndex = 0;
    gate.object_type_index = 1;
    gate.extraInfo = gpGame->generatorPool.size();
    generator home;
    home.guards.Initialize();
    home.genClass = CREATURE_GENERATOR_4;
    home.genType = 0;
    home.type[0] = eCreatureAirElemental;
    home.type[1] = eCreatureFireElemental;
    home.type[2] = eCreatureEarthElemental;
    home.type[3] = eCreatureWaterElemental;
    home.set_owner(0);
    gpGame->generatorPool.push_back(home);
    const type_point at(3, 1, 0);
    for (int stock = 0; stock <= 3; ++stock) {
        Era::store(Era::Mithril, 0, stock);
        check(!Era::enhance(&gate, at, 0, false) && Era::read(Era::Mithril, 0) == stock &&
              gpGame->generatorPool.back().type[0] == eCreatureAirElemental,
              "an underfunded Conflux order changes no creatures or bars");
    }
    Era::store(Era::Mithril, 0, 4);
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(Era::enhance(&gate, at, 0, true) && Headless::answers.empty() &&
          gpGame->generatorPool.back().type[1] == eCreatureFireElemental && Era::read(Era::Mithril, 0) == 4,
          "declining a funded Conflux keeps every bar");
    check(Era::enhance(&gate, at, 0, false) && !Era::read(Era::Mithril, 0) &&
          gpGame->generatorPool.back().type[0] == eCreatureStormElemental &&
          gpGame->generatorPool.back().type[1] == eCreatureEnergyElemental &&
          gpGame->generatorPool.back().type[2] == eCreatureMagmaElemental &&
          gpGame->generatorPool.back().type[3] == eCreatureIceElemental,
          "four bars upgrade all four Conflux dwellings");
    gpGame->generatorPool.pop_back();
    Era::store(Era::Mithril, 0, -2);
    gpGame->week = 2;
    gpGame->day = 1;
    Era::TurnOrder service(Era::TurnPhaseBegin, 0, false);
    check(service.before(2900) && Era::read(Era::BankDate, 0) != 8 && service.before(2800),
          "the market lender collects at priority 2900");
    check(Era::read(Era::BankDate, 0) == 8 && Era::read(Era::LoanDebt, 0) == 6 &&
          Era::read(Era::Mithril, 0) == -2, "the bank collects nothing from a negative balance");
    playerData before = gpGame->player[5];
    check(!canRemit(0, 5, WOOD, 51) && !canRemit(0, 5, ABANDONED, 1) &&
          gpGame->player[0].resources[WOOD] == 50 && Era::read(Era::Mithril, 0) == -2 &&
          !Era::read(Era::Mithril, 5), "an exact transfer still needs enough wood or Mithril");
    Era::store(Era::Mithril, 0, 2);
    Era::store(Era::Mithril, 5, INT_MAX - 1);
    check(!canRemit(0, 5, -1, 0) && gpGame->player[0].resources[WOOD] == 50 &&
          Era::read(Era::Mithril, 0) == 2, "a recipient overflow rejects the whole transfer");
    Era::store(Era::Mithril, 0, -2);
    Era::store(Era::Mithril, 5, 3);
    const int local = giThisGamePos;
    giThisGamePos = 0;
    gpGame->townPool.resize(gpGame->townPool.size() + 1);
    town& market = gpGame->townPool.back();
    market.id = int(gpGame->townPool.size()) - 1;
    market.playerOwner = 0;
    market.townType = eTownCastle;
    market.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[MARKETPLACE_ID]);
    Headless::answers.push_back(3);
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_1);
    Era::office(market);
    gpGame->townPool.pop_back();
    check(Headless::answers.empty() && !gpGame->player[0].resources[WOOD] &&
          gpGame->player[5].resources[WOOD] == 100 && Era::read(Era::Mithril, 0) == -2 &&
          Era::read(Era::Mithril, 5) == 3 && Era::read(Era::LoanDebt, 0) == 6,
          "Transfer All sends wood but leaves the Mithril shortfall and loan with the borrower");
    Headless::silence();
    giThisGamePos = local;
    gpGame->player[5] = before;
}

// 14 wog, lines 26 and 421. Sunday gives one bar with option 36,
// otherwise 350 gold even on a map full of Mithril piles.
static void checkEstateMithril()
{
    hero* who = gpGame->GetHero(eHeroLoynis);
    hero previous = *who;
    playerData& p = gpGame->player[0];
    playerData party = p;
    const int day = gpGame->day, week = gpGame->week, month = gpGame->month;
    gpGame->day = 7;
    gpGame->week = gpGame->month = 1;
    who->initialize(eHeroLoynis);
    who->playerOwner = 0;
    who->Level = 10;
    who->SSLevel[eSecSkillEstates] = eMasteryAdvanced;
    p.numHeroes = 1;
    p.heroes[0] = eHeroLoynis;
    p.resources[GOLD] = 123;
    check(Era::beginScenario(true, "wog_estates_ii\nwog_bank\nwog_mithril 6\n") && Era::hasMithril() &&
          !Era::mithrilEnhancements(), "piles and mills together do not enable Mithril Enhancements");
    // These profiles bypass loadState, which normally activates the map
    // before the bank opens or the first turn can settle a loan.
    Era::startMemory();
    Era::store(Era::EstateChoice, who->id, 8);
    Era::TurnOrder(Era::TurnPhaseBegin, 0, false).before(1999);
    check(p.resources[GOLD] == 473 && !Era::read(Era::Mithril, 0) &&
          Era::read(Era::EstateGift, who->id) == GOLD + 1, "Sunday Estates pays gold without option 36");
    checkMithrilLoan(false);
    check(Era::beginScenario(true, "wog_estates_ii\nwog_bank\nwog_mithril 1\n") && Era::mithrilEnhancements(),
          "enable Mithril Enhancements without piles or mills");
    Era::startMemory();
    Era::store(Era::EstateChoice, who->id, 8);
    Era::TurnOrder(Era::TurnPhaseBegin, 0, false).before(1999);
    check(p.resources[GOLD] == 473 && Era::read(Era::Mithril, 0) == 1 &&
          Era::read(Era::EstateGift, who->id) == 8, "Sunday Estates pays a bar with option 36");
    const char* title = gSecondarySkillLevels[eMasteryAdvanced - 1];
    gSecondarySkillLevels[eMasteryAdvanced - 1] = "Advanced";
    check(Era::chooseSkill(who, eSecSkillEstates, 1, true) && Headless::heard("sunday yields"),
          "the Estates icon describes the resource of the same morning");
    gSecondarySkillLevels[eMasteryAdvanced - 1] = title;
    checkMithrilLoan(true);
    checkMithrilUniversity(who);
    checkConfluxTransfer();
    Era::endScenario();
    gpGame->day = day;
    gpGame->week = week;
    gpGame->month = month;
    *who = previous;
    p = party;
}

static void checkSaveListener(Era::Listener& who)
{
    check(Era::firstListener(Era::onSave, who) && !strcmp(who.module, "quick_savings") &&
          Era::activeListener(who) && Era::subscribed(Era::onSave, who.module) &&
          !Era::subscribed(Era::onNewGame, who.module), "look up Quick Savings by event and module");
    Era::Listener changed = who;
    changed.module[0] = 'X';
    check(!Era::activeListener(changed), "listener lookup checks the full module name");
    changed = who;
    changed.index = ~0u;
    check(!Era::activeListener(changed), "listener lookup checks the resolved index");
    changed = who;
    changed.priority ^= 1;
    check(!Era::activeListener(changed), "listener lookup checks the event priority");
    Era::Save event = { Era::Autosave, 5, 0 };
    Era::SaveResult name = {{0}};
    check(!Era::dispatchOne(Era::onNewGame, who, &event, sizeof(event), &name, sizeof(name)) &&
          !name.slot[0] && Era::emitOne(who, event, name) && !strcmp(name.slot, "5_End"),
          "only a matching typed event reaches the selected subscriber");
}

// Use a clean game so all three normal filename suffixes pass through
// the real writer and reader. The campaign-win save path skips adventure UI.
static void createProfileSaves(const std::string& longest, const std::string& vanilla)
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
    checkEstateMithril();
    Era::beginScenario(false);
    Era::store(Era::Mithril, 0, 42);
    char slot[] = "Quick";
    gpCurPlayer->resources[GOLD] = 8888;
    const int savedAuto = gConfig.AutoSave;
    gConfig.AutoSave = 1;
    const std::string ordinary = std::string((*GameText)[GENERAL_TEXT_AUTOSAVE_NAME]) + ".GM1";
    message endTurn;
    endTurn.id = MESSAGE_WIDGET;
    endTurn.codeX = widget::WIDGET_SELECT;
    endTurn.codeY = TAdventureMapWindow::END_TURN_ID;
    endTurn.qualifier = endTurn.mouseX = endTurn.mouseY = 0;
    // The E hotkey forwards both messages. A real mouse click on the
    // button delivers only the release to the adventure manager.
    Era::screenInput(Era::AdventureScreen, endTurn);
    endTurn.codeX = widget::WIDGET_DESELECT;
    Era::screenInput(Era::AdventureScreen, endTurn);
    gpGame->saveForTurn(Era::takeEndTurnClick());
    check(completeSaveStream(ordinary.c_str()) && !completeSaveStream("5_End.GM1"),
          "E keeps the ordinary autosave on key release");
    Era::screenInput(Era::AdventureScreen, endTurn);
    gpGame->saveForTurn(Era::takeEndTurnClick());
    check(completeSaveStream("5_End.GM1") && !Era::takeEndTurnClick(),
          "a confirmed end-turn click names just one save");
    check(gpGame->SaveGame(slot, true, true, false, false) && completeSaveStream("Quick.GM1"),
          "write a profile game at compression level zero");
    message quick;
    quick.id = MESSAGE_KEY_DOWN;
    quick.codeX = 0x3f; // F5
    quick.qualifier = quick.mouseX = quick.mouseY = 0;
    // The button handler takes the click before the movement reminder.
    // On refusal it returns without passing the click to NextPlayer.
    gpGame->day = 6;
    Era::screenInput(Era::AdventureScreen, endTurn);
    check(Era::takeEndTurnClick(), "the canceled reminder had a real button click");
    gbRemoteOn = 1;
    check(!Era::saveGame(Era::ShortcutF5), "network saves bypass Quick Savings");
    gbRemoteOn = 0;
    gpCurPlayer->resources[GOLD] = 8765;
    check(Era::screenInput(Era::AdventureScreen, quick) && !strcmp(gpGame->cGameFilename, "Quick"),
          "F5 after canceling End Turn saves to Quick");

    Era::screenInput(Era::AdventureScreen, endTurn);
    check(Era::takeEndTurnClick(), "cancel a second end-turn click");
    gpGame->saveForTurn(false);
    check(completeSaveStream(ordinary.c_str()) && !completeSaveStream("6_End.GM1"),
          "the next non-click turn still writes an ordinary autosave");
    message daySave = quick;
    daySave.codeX = 0x1f;
    Era::screenInput(Era::AdventureScreen, endTurn);
    check(Era::takeEndTurnClick(), "cancel End Turn before pressing S");
    gpCurPlayer->resources[GOLD] = 7654;
    check(Era::screenInput(Era::AdventureScreen, daySave) && completeSaveStream("6.GM1") &&
          !completeSaveStream("6_End.GM1"), "S after canceling End Turn uses the day slot");
    gConfig.AutoSave = savedAuto;

    // Shift+S reaches the save window. Use the same explicit filename
    // and suffix arguments as advmgr.cpp SaveGame after the user picks a slot.
    gpGame->day = 5;
    Era::screenInput(Era::AdventureScreen, endTurn);
    check(Era::takeEndTurnClick(), "cancel End Turn before a manual save");
    message manual = quick;
    manual.codeX = 0x1f; // S
    manual.qualifier = MESSAGE_MODIFIER_SHIFT;
    gpCurPlayer->resources[GOLD] = 4321;
    check(!Era::screenInput(Era::AdventureScreen, manual) &&
          gpGame->SaveGame("Chosen.GM1", false, false, true, false),
          "a named save after canceling End Turn keeps the player's slot");
    gpCurPlayer->resources[GOLD] = 1234;
    check(Era::screenInput(Era::AdventureScreen, quick) && completeSaveStream("Quick.GM1"),
          "F5 replaces a complete profile game without requiring a rollover window");
    checkFailedSave();
    gpCurPlayer->resources[GOLD] = 2345;
    gpGame->is_tutorial = true;
    strcpy(suffix, ".TGM");
    check(gpGame->SaveGame(slot, true, true, true, false) && SavedGameExists(slot),
          "a named tutorial save keeps the TGM slot");
    gpGame->is_tutorial = false;
    gpCurPlayer->resources[GOLD] = 3456;
    const ChronicleChecks::Chapter& first = ChronicleChecks::chapters[0];
    const char* campaignFile = "fixture.h3c";
    t_campaign_header chapter(first.file);
    if (chapter.open()) {
        campaignFile = first.file;
        gpGame->sCampaign.selectCampaign(CAMPAIGN_CUSTOM, campaignFile);
        Era::store(Era::Mithril, 0, 42);
        check(gpGame->sCampaign.m_mapScores.size() == first.count,
              "save the selected campaign with the installed chapter's regions");
    } else {
        gpGame->sCampaign.CampaignFilename = campaignFile;
        gpGame->sCampaign.iCurrentCampaign = CAMPAIGN_CUSTOM;
        gpGame->sCampaign.m_mapScores.resize(3);
    }
    gpGame->sCampaign.set_scenario(2);
    gbInCampaign = true;
    strcpy(suffix, ".CGM");
    check(gpGame->SaveGame(slot, true, true, true, false) && SavedGameExists(slot),
          "campaign uses the profile's CGM slot");
    gpCurPlayer->resources[GOLD] = 4567;
    check(gpGame->SaveGame(longest.c_str(), true, true, true, false),
          "write a campaign save at the profile path limit");
    strcpy(suffix, ".GM1");
    std::string original, currentProfile;
    const std::string different = "es_hero_limit 6\n";
    check(savedVersion("Quick.GM1") == SAVE_FORMAT_WIDE_POOLS &&
          Era::readFile(Era::profileConfig(), original) && Era::replaceFile(Era::profileConfig(), different),
          "change the launcher profile after a scripted save");
    Era::Listener beforeLoad;
    checkSaveListener(beforeLoad);
    reloadProfileSave("5_End.GM1", 8888, NULL);
    Era::Save request = { Era::Autosave, 5, 0 };
    Era::SaveResult proposal = {{0}};
    check(Era::subscribed(Era::onSave, "quick_savings") && !Era::activeListener(beforeLoad) &&
          !Era::emitOne(beforeLoad, request, proposal) && !proposal.slot[0] && !Era::nextListener(beforeLoad),
          "restoring the same subscription from a save invalidates the previous cursor");
    reloadProfileSave(ordinary.c_str(), 8765, NULL, 6);
    reloadProfileSave("6.GM1", 7654, NULL, 6);
    reloadProfileSave("Chosen.GM1", 4321, NULL);
    reloadProfileSave("Quick.GM1", 1234, NULL);
    if (Era::weekly())
        checkWoGSaveSequence();
    checkLargePools();
    reloadProfileSave("Quick.CGM", 3456, campaignFile);
    reloadProfileSave("Quick.TGM", 2345, NULL);
    reloadProfileSave(longest.c_str(), 4567, campaignFile);

    gpGame->sCampaign.set_scenario(3);
    check(Era::beginScenario(false) && Era::maxHeroes() == 6 && !Era::weekly() &&
          strcmp(akHeroTraits[first.hero].m_small_portrait_name, "TarnumWS.pcx") &&
          Era::readFile(Era::profileConfig(), currentProfile) && currentProfile == different,
          "loading a campaign restored its own scripts and kept the next map's profile intact");
    check(!Era::subscribed(Era::onSave, "quick_savings"), "the next scenario uses its own listeners");
    Era::endScenario();
    gbInCampaign = false;
    char legacy[] = "Legacy.GM1";
    check(gpGame->SaveGame(legacy, true, true, true, false) && savedVersion(legacy) == 42 &&
          gpGame->LoadGame(legacy, 0, 0) && Era::maxHeroes() == 6,
          "a version 42 save uses the profile on disk");
    char path[MAX_PATH];
    if (Era::savePath(path, legacy))
        DeleteFileA(path);
    checkUnscriptedWideSave(vanilla);
    check(!original.empty() && Era::replaceFile(Era::profileConfig(), original), "restore the profile after reloads");
    Era::endScenario();
    // A readable gzip stream is not enough to start the game. Stop
    // before object placement or turn initialization on a short header.
    const char* incomplete = "incomplete.h3m";
    {
        TGzFile out(incomplete, "wb6");
        int version = game::MapVersion;
        out.write(&version, sizeof(version));
    }
    gpGame->SetupOrigData();
    check(!gpGame->NewMap(".", incomplete, NULL, GAME_TYPE_DEFAULT) &&
          !gbInNewGameSetup && !Era::running(),
          "a truncated map cannot enter the game under a valid script profile");
    DeleteFileA(incomplete);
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

// An arbitrary file can win the startup scan, even if the load dialog
// later filters it out. Use fixed dates older than the new directory.
static bool datedFile(const std::string& path, DWORD high)
{
    HANDLE file = CreateFileA(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    const FILETIME time = {0, high};
    const bool dated = SetFileTime(file, NULL, NULL, &time) != 0;
    CloseHandle(file);
    return dated;
}

// Exercise button::Main, Select and Deselect before the game opens a map.
// The integration executable has no display surface.
class StartupKeyButton : public button {
public:
    virtual void Draw() const {}
};

static void checkHeldMenuKey(bool modded)
{
    heroWindowManager* previous = gpWindowManager;
    sample* click = button::click_sample;
    const u32 timer = glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT];
    heroWindowManager manager;
    manager.isWaitingForFadeIn = true;
    gpWindowManager = &manager;
    button::click_sample = NULL;
    heroWindow front(0, 0, 32, 32, 0);
    StartupKeyButton item;
    item.parentWindow = &front;
    item.set_hotkey(KEYCODE_E);
    message down;
    memset(&down, 0, sizeof(down));
    down.id = MESSAGE_KEY_DOWN;
    down.codeX = KEYCODE_E;
    message repeat = down, up = down;
    up.id = MESSAGE_KEY_UP;
    check(item.Main(down) == MESSAGE_DISPATCH_FORWARD && down.id == MESSAGE_WIDGET &&
          down.codeX == widget::WIDGET_SELECT, "the menu button handles the first press");
    check(item.Main(repeat) == MESSAGE_DISPATCH_FORWARD &&
          (modded ? repeat.id == MESSAGE_KEY_DOWN && repeat.codeX == KEYCODE_E
                  : repeat.id == MESSAGE_WIDGET && repeat.codeX == widget::WIDGET_SELECT),
          modded ? "ERA ignores a repeated hotkey before the map starts" : "Complete repeats the selection");
    check(item.Main(up) == MESSAGE_DISPATCH_FORWARD && up.id == MESSAGE_WIDGET &&
          up.codeX == widget::WIDGET_DESELECT, "the menu button handles the release");
    glTimers[GLOBAL_BUTTON_REPEAT_TIMER_SLOT] = timer;
    button::click_sample = click;
    gpWindowManager = previous;
}

static void checkStartupSelection(const std::string& root, bool modded)
{
    const std::string games = root + "\\Games\\";
    const std::string earlier = games + "Earlier.GM1", later = games + "Later";
    const std::string folder = games + "Folder.GM1";
    const std::string prior = lastSaveName;
    check(datedFile(earlier, 0x01D5C036) && datedFile(later, 0x01D5C037) && CreateDirectoryA(folder.c_str(), NULL),
          "create two files and a newer directory in the selected profile");
    check(Era::preflightProfile() && bool(Era::menuRevision()) == modded && !Era::running(),
          "startup keeps only the selected pregame rules");
    checkHeldMenuKey(modded);
    check(Era::profilePatches() == modded, "the menu applies only the selected profile's patches");
    if (modded) {
        heroWindowManager windows;
        windows.FadeScreen(FADE_TO_BLACK, DEFAULT_FADE_SPEED, true);
        check(!windows.isWaitingForFadeIn, "the menu never fades to black before the first scenario");
    }
    const int seed = lastSeed();
    SRand(2306);
    check(!Era::running() && Random(1, 1000) == (modded ? 732 : 570),
          "the scenario picker uses the selected generator before loading the map");
    SRand(seed);
    if (modded) {
        check(!strcmp(lastSaveName, "Later"), "ERA includes extensionless files and skips directories");
        check(!SaveValid(std::string(120, 'x').c_str()), "reject an oversized inherited save field");
    } else {
        check(prior == lastSaveName, "vanilla leaves the remembered save alone");
    }
    strcpy(lastSaveName, prior.c_str());
    DeleteFileA(earlier.c_str());
    DeleteFileA(later.c_str());
    RemoveDirectoryA(folder.c_str());
}

static void checkProfileSlots(const std::string& vanilla, const std::string& modded)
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
    check(ok && !Era::profileConfig(), "empty launcher profile skips adjacent era.cfg");
    if (!ok)
        return;
    checkStartupSelection(vanilla, false);
    {
        u32 last = 0;
        check(Era::pollDue(0x80000010UL, last) && last == 0x80000010UL,
              "an ERA turn can warn on a system up for over 25 days");
        check(!Era::pollDue(0x8000004bUL, last) && Era::pollDue(0x8000004cUL, last) &&
              last == 0x8000004cUL, "the first 59 milliseconds do not postpone the 60th");
        last = 0xfffffffeUL;
        check(!Era::pollDue(57, last) && Era::pollDue(58, last) && last == 58,
              "the ERA turn clock crosses the tick counter wrap");
    }
    check(GetFileAttributesA(lock.c_str()) != (DWORD)-1, "vanilla profile held while playing");
    {
        HANDLE first = Era::createGameEvent();
        HANDLE second = Era::createGameEvent();
        check(first && !second, "Complete permits only one copy in the session");
        if (first)
            CloseHandle(first);
        if (second)
            CloseHandle(second);
    }
    Era::beginScenario(false);
    check(Era::maxHeroes() == 8 && Era::maxSkills() == 8, "vanilla launcher profile");
    check(onlyEngineListeners(false), "a vanilla profile has no engine or script listeners");
    {
        const int before = lastSeed();
        SeedBattleRandom(2306);
        Era::ObstacleRolls rolls;
        check(VisualRandom(0, 32767) == 7569 && CombatChoiceRandom(0, 32767) == 20936 &&
              CombatTrackRandom(0, 32767) == 26641 && SRandom(0, 32767) == 16214,
              "an unmodified battle keeps the original shared sequence");
        SRand(before);
    }
    checkTextEntry(false);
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
    fprintf(file, "es_hero_limit 3\n%s", wogPreset);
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
    {
        HANDLE vanillaGame = CreateEventA(NULL, 0, 0, "Heroes III");
        HANDLE moddedGame = Era::createGameEvent();
        check(vanillaGame && moddedGame, "an independently locked ERA profile can run alongside Complete");
        if (vanillaGame)
            CloseHandle(vanillaGame);
        if (moddedGame)
            CloseHandle(moddedGame);
    }
    HANDLE write = CreateFileA(config.c_str(), GENERIC_WRITE, FILE_SHARE_READ,
                               NULL, OPEN_EXISTING, 0, NULL);
    check(write == INVALID_HANDLE_VALUE, "running profile keeps its config stable");
    if (write != INVALID_HANDLE_VALUE)
        CloseHandle(write);
    checkStartupSelection(modded, true);
    checkWoGOptions(modded);
    checkGarrisonMenu(modded);
    checkTrainingMenu(modded);
    Era::beginScenario(true);
    check(Era::maxHeroes() == 3 && Era::maxSkills() == 8 && Era::weekly(),
          "DLL reads selected config and pack beside executable");
    checkSavedChoices(modded);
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
    createProfileSaves(longest, vanilla);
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
    Headless::allowReports = true;
    check(file && Era::setupProfile() && !Era::preflightProfile(),
          "invalid launcher modules fail before loading game assets");
    Headless::allowReports = false;
}

static void checkUnarmedCombat()
{
    TestBattle context;
    advManager* previous = gpAdvManager;
    playerData* player = gpCurPlayer;
    const int current = giCurPlayer, visible = bShowIt;
    const int control = gbThisNetGotAdventureControl;
    const int people = giNumHumanPlayers, local = giThisGamePos;
    giThisGamePos = 0;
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
        giNumHumanPlayers = side ? 2 : 1;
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
        // Save Before Battle runs before DoCombat checks for an empty army.
        if (side == COMBAT_ATTACKER) {
            char slot[MAX_PATH];
            check(completeSaveStream("BATTLE!.GM1"), "The local attack saves the game before combat");
            check(!strcmp(saved_game_filename, "BATTLE!") && !strcmp(lastSaveName, "BATTLE!.GM1"),
                  "Save and Load both select the committed battle slot");
            if (Era::savePath(slot, "BATTLE!.GM1"))
                DeleteFileA(slot);
        } else {
            char slot[MAX_PATH];
            check(Era::savePath(slot, "BATTLE!.GM2") && GetFileAttributesA(slot) == (DWORD)-1,
                  "A remote attack leaves the local pre-battle slot alone");
        }
        gpCurPlayer->currHero = selected;
        gpCurPlayer->isHuman = human;
    }
    delete gpAdvManager;
    gpAdvManager = previous;
    gpCurPlayer = player;
    giCurPlayer = current;
    bShowIt = visible;
    giNumHumanPlayers = people;
    giThisGamePos = local;
    gbThisNetGotAdventureControl = control;
}

static void checkProfileId()
{
    const char* alphabet = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    const unsigned values[] = { 0, 25, 26, 35, 36, INT_MAX, 0x80000000u,
                                0x80000001u, 0xFFFFFFFEu, 0xFFFFFFFFu };
    for (int i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        const unsigned total = values[i];
        check(Era::profileIdCharacter(total, false, true) == alphabet[total % 36] &&
              Era::profileIdCharacter(total, true, true) == alphabet[total % 26],
              "the three profile characters stay in range across timer wrap");
        check(Era::profileIdCharacter(total, true, false) == 'A' + int(total) % 26,
              "an inactive profile keeps Complete's first character");
        const int old = int(total) % 36;
        const char last = Era::profileIdCharacter(total, false, false);
        check((old >= 0 && last == alphabet[old]) || (old < 0 && last && strchr(alphabet, last)),
              "all defined Complete alphabet lookups stay intact");
    }
}

static void checkProfiles()
{
    checkProfileId();
    char folder[MAX_PATH];
    if (!Headless::profileFolder(folder)) {
        check(false, "temporary profile directory");
        return;
    }

    Era::endScenario();
    std::string vanilla = std::string(folder) + "\\Vanilla";
    std::string modded = std::string(folder) + "\\With scripts ";
    modded.append(187 - modded.size(), 'a');
    if (CreateDirectoryA(vanilla.c_str(), NULL) && CreateDirectoryA(modded.c_str(), NULL))
        checkProfileSlots(vanilla, modded);
    else
        check(false, "two different profiles");

    SetEnvironmentVariableA("H3ERA_PROFILE", NULL);
    char path[MAX_PATH];
    check(Era::setupProfile() && !Era::profileDirectory() &&
          Era::savePath(path, "Autosave.GM1") && !stricmp(path, "Games\\Autosave.GM1"),
          "manual layout restored");
    {
        const int seed = lastSeed();
        check(Era::preflightProfile() && !Era::running() && !Era::profileConfig(),
              "a manual start reads the adjacent config and holds no launcher lock");
        SRand(2306);
        check(Random(1, 1000) == 732, "the adjacent config selects ERA rolls before the first map");
        gbRemoteOn = 1;
        SRand(2306);
        check(Random(1, 1000) == 570, "network play keeps the unmodified generator");
        gbRemoteOn = 0;
        SRand(seed);
    }
    DeleteFileA((modded + "\\Games\\5_End.GM1").c_str());
    DeleteFileA((modded + "\\Games\\6.GM1").c_str());
    DeleteFileA((modded + "\\Games\\" + (*GameText)[GENERAL_TEXT_AUTOSAVE_NAME] + ".GM1").c_str());
    DeleteFileA((modded + "\\Games\\Chosen.GM1").c_str());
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
