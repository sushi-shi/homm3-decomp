// Checks of the platform layer that need no game data: the Microsoft random
// sequence and game path resolution among them.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include "../../src/Platform/Desktop/InstalledGame.h"
#include "../../src/Platform/Files.h"
#include "../../src/Platform/Host.h"
#include "../../src/Platform/InputReplay.h"
#include "../../src/Platform/Session.h"
#include "Platform/File.h"
#include "Platform/Utf8.h"
#include "Platform/Folder.h"
#include "Platform/GzFile.h"
#include "Platform/Random.h"
#include "Platform/Settings.h"
#include "Platform/Surface.h"
#include "Platform/Pcx.h"

namespace {

i32 g_failures = 0;

void check(bool passed, const std::string& what)
{
    if (!passed) {
        fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

std::vector<i32> draws(i32 count)
{
    std::vector<i32> values;
    for (i32 i = 0; i < count; ++i)
        values.push_back(platform::msvcRand());
    return values;
}

// The first values of the Microsoft runtime are widely published for
// seeds 1 (also a new thread's state) and 0. The two single values
// follow by hand from the formula: seed 0xffffffff is -1, so the state
// becomes 2531011 - 214013 = 0x235ac6; seed 0x80000000 times an odd
// multiplier stays 0x80000000, plus 0x269ec3 gives 0x80269ec3, whose
// top bit the mask drops.
void checkRandom()
{
    const std::vector<i32> seedOne = { 41, 18467, 6334, 26500, 19169, 15724, 11478, 29358, 26962, 24464 };
    const std::vector<i32> seedZero = { 38, 7719, 21238, 2437, 8855, 11797, 8365, 32285, 10450, 30612 };

    std::vector<i32> fresh;
    std::thread([&fresh] { fresh = draws(10); }).join();
    check(fresh == seedOne, "a new thread starts with seed 1");

    platform::msvcSrand(0);
    check(draws(10) == seedZero, "seed 0");
    std::vector<i32> other;
    std::thread([&other] { other = draws(1); }).join();
    check(other == std::vector<i32>(1, 41), "a thread's seed leaves other threads alone");
    platform::msvcSrand(1);
    check(draws(10) == seedOne, "seed 1 restarts the default sequence");

    platform::msvcSrand(0xffffffffu);
    check(platform::msvcRand() == 0x23, "seed 0xffffffff wraps");
    platform::msvcSrand(0x80000000u);
    check(platform::msvcRand() == 0x26, "the mask drops bit 31");

    platform::msvcSrand(12345);
    bool inRange = true;
    for (i32 i = 0; i < 100000; ++i) {
        const i32 value = platform::msvcRand();
        inRange = inRange && value >= 0 && value <= platform::MSVC_RAND_MAX;
    }
    check(inRange, "values stay within MSVC_RAND_MAX");
}

void writeFile(const std::string& path, const char* text)
{
    FILE* file = fopen(path.c_str(), "wb");
    if (file) {
        fputs(text, file);
        fclose(file);
    }
}

std::string resolved(const std::string& path, bool* found)
{
    const auto gamePath = utf8::View::parse(path.c_str());
    *found = platform::fileExists(gamePath);
    return platform::systemPathOf(gamePath).bytes();
}

//     root/Data/H3bitmap.lod
//     root/twins/abc
//     root/twins/ABC
void checkPaths()
{
    char name[] = "/tmp/homm3-paths-XXXXXX";
    check(mkdtemp(name) != nullptr, "a temporary directory");
    const std::string root = name;
    mkdir((root + "/Data").c_str(), 0700);
    mkdir((root + "/twins").c_str(), 0700);
    writeFile(root + "/Data/H3bitmap.lod", "LOD");
    writeFile(root + "/twins/abc", "lower");
    writeFile(root + "/twins/ABC", "upper");

    // A Mac's volume usually takes DATA for Data by itself. Any spelling is
    // the file's own there, and no two files differ only in case.
    const bool anyCase = access((root + "/DATA").c_str(), F_OK) == 0;
    auto same = [anyCase](const std::string& path, const std::string& expected) {
        return anyCase ? strcasecmp(path.c_str(), expected.c_str()) == 0 : path == expected;
    };
    bool found = false;
    check(same(resolved(root + "\\DATA\\h3bitmap.lod", &found), root + "/Data/H3bitmap.lod") && found,
          "backslashes and letter case");
    check(same(resolved(root + "//data/", &found), root + "/Data/") && found,
          "a repeated separator and a trailing one");
    check(same(resolved(root + "/DATA/Saved.gm1", &found), root + "/Data/Saved.gm1") && !found,
          "a new name keeps its spelling");
    check(resolved(root + "/missing/DATA", &found) == root + "/missing/DATA" && !found,
          "nothing after a missing directory is matched");
    check(resolved(root + "/twins/abc", &found) == root + "/twins/abc" && found,
          "the exact spelling wins");
    check(resolved(root + "/twins/Abc", &found) == root + "/twins/Abc" && found == anyCase,
          "two spellings that differ only in case are ambiguous");
    const std::string deep = root + "/Data/" + std::string(260, 'x');
    check(resolved(deep, &found) == deep && !found, "a long new name is not truncated");

    // A folder where the new file is to be written first.
    const std::string whole = root + "/twins/whole";
    const auto isSaved = [&whole](const std::string& data) {
        std::ifstream file(whole, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), {}) == data;
    };
    check(platform::writeWholeFile(utf8::View::parse(whole.c_str()), "first") && isSaved("first"), "a new file");
    check(platform::writeWholeFile(utf8::View::parse(whole.c_str()), std::string("2\0nd", 4)) && isSaved(std::string("2\0nd", 4)),
          "one that takes the place of another");
    check(access((whole + ".new").c_str(), F_OK) != 0, "nothing is left beside it");
    const std::string link = root + "/Data/link";
    using std::filesystem::perms;
    std::filesystem::permissions(whole, perms::owner_read | perms::owner_write);
    const perms kept = std::filesystem::status(whole).permissions();
    check(platform::writeWholeFile(utf8::View::parse(whole.c_str()), "again") && std::filesystem::status(whole).permissions() == kept,
          "the permissions stay");
    // On Windows a user may need a right to make links.
    std::error_code refused;
    std::filesystem::create_symlink("../twins/whole", link, refused);
    if (!refused)
        check(platform::writeWholeFile(utf8::View::parse(link.c_str()), "linked") && isSaved("linked") && std::filesystem::is_symlink(link),
              "a link stays, and the file that it names is written");
    check(platform::writeWholeFile(utf8::View::parse(whole.c_str()), std::string("2\0nd", 4)), "the second text again");
    mkdir((whole + ".new").c_str(), 0700);
    check(!platform::writeWholeFile(utf8::View::parse(whole.c_str()), "third") && errno == EISDIR && isSaved(std::string("2\0nd", 4)),
          "the old file stays if the new one cannot be written");

    FILE* file = platform::openFile(utf8::View::parse((root + "\\data\\H3BITMAP.LOD").c_str()), "rb");
    char text[4] = { 0 };
    check(file && fread(text, 1, 3, file) == 3 && strcmp(text, "LOD") == 0,
          "openFile reads through a game path");
    if (file)
        fclose(file);
    file = platform::openFile(utf8::View::parse((root + "\\DATA\\Saved.gm1").c_str()), "wb");
    check(file != nullptr, "openFile creates a file in a resolved directory");
    if (file)
        fclose(file);
    struct stat status;
    check(stat((root + "/Data/Saved.gm1").c_str(), &status) == 0, "the new file is in Data");

    // The modes of game::SaveGame, with a compression level in the middle.
    for (const char* mode : { "wb6+", "wb0+" }) {
        const std::string saved = root + "\\DATA\\Saved.gm1";
        char game[] = "a saved game", loaded[sizeof(game)] = { 0 };
        gzFile written = platform::openGzFile(utf8::View::parse(saved.c_str()), mode);
        check(written && gzwrite(written, game, sizeof(game)) == sizeof(game)
                  && gzclose(written) == Z_OK,
              "a saved game is written");
        gzFile read = platform::openGzFile(utf8::View::parse(saved.c_str()), "rb");
        check(read && gzread(read, loaded, sizeof(loaded)) == sizeof(loaded)
                  && gzclose(read) == Z_OK && strcmp(loaded, game) == 0,
              "a saved game is read back");
    }
    check(!platform::openGzFile(utf8::View::parse((root + "\\DATA\\none.gm1").c_str()), "rb"), "no such saved game");

    std::filesystem::remove_all(root);
}

}

// A recording writes each action with formatAction; parseReplay must read
// the same actions back.
void checkReplayFormat()
{
    const char* script =
        "# a comment\n"
        "0 date 1766400000\n"
        "250 move 10 20\n"
        "+5 click 799 599\n"
        "+0 key-down \"Left Shift\"\n"
        "+1 key-up \"Left Shift\"\n"
        "+1 key-down \"Left Shift\" U+0444\n"
        "+1 right-down 1 2\n"
        "+1 right-up 1 2\n"
        "+1 focus-lost\n"
        "+1 focus-gained\n"
        "+1 minimize\n"
        "+1 restore\n"
        "+1 advance 25\n"
        "+1 shot name\n"
        "+1 close\n"
        "+1 exit 3\n";
    std::vector<platform::ReplayAction> actions;
    std::string error;
    check(platform::parseReplay(script, actions, error), "the replay parses: " + error);
    check(actions.size() == 17, "seventeen actions");
    std::string written;
    for (const platform::ReplayAction& action : actions)
        written += platform::formatAction(action) + "\n";
    std::vector<platform::ReplayAction> again;
    check(platform::parseReplay(written, again, error), "the written actions parse: " + error);
    bool same = again.size() == actions.size();
    for (std::size_t i = 0; same && i < actions.size(); ++i) {
        same = again[i].time == actions[i].time && again[i].kind == actions[i].kind
            && again[i].x == actions[i].x && again[i].y == actions[i].y
            && again[i].name == actions[i].name && again[i].status == actions[i].status
            && again[i].seconds == actions[i].seconds && again[i].typed == actions[i].typed;
    }
    check(same, "formatAction and parseReplay agree");
    check(!actions.empty() && actions[0].seconds == 1766400000, "the date");
    check(!platform::parseReplay("5 date 1\n", again, error), "a date belongs at time 0");
}

bool isRect(const RECT& rect, i32 left, i32 top, i32 right, i32 bottom)
{
    return rect.left == left && rect.top == top && rect.right == right && rect.bottom == bottom;
}

void checkRects()
{
    const RECT first = { 10, 10, 30, 30 };
    const RECT second = { 20, 0, 50, 15 };
    const RECT apart = { 30, 30, 40, 40 };
    const RECT empty = { 5, 5, 5, 9 };
    RECT result;
    platform::intersectRect(&result, &first, &second);
    check(isRect(result, 20, 10, 30, 15), "the common part");
    platform::intersectRect(&result, &first, &apart);
    check(isRect(result, 0, 0, 0, 0), "nothing in common is at the origin");
    platform::unionRect(&result, &first, &second);
    check(isRect(result, 10, 0, 50, 30), "the rectangle around both");
    platform::unionRect(&result, &empty, &second);
    check(isRect(result, 20, 0, 50, 15), "an empty rectangle adds nothing");
    platform::unionRect(&result, &empty, &empty);
    check(isRect(result, 0, 0, 0, 0), "nothing around nothing");
}

void checkSurfaces()
{
    platform::Surface from = platform::createSurface(4, 4);
    platform::Surface to = platform::createSurface(8, 8);
    platform::SurfacePixels source = platform::surfacePixels(from);
    platform::SurfacePixels target = platform::surfacePixels(to);
    check(target.width == 8 && target.height == 8 && target.pitch == 16, "the size and pitch");
    platform::fillSurface(from, 7);
    source.pixels[1] = 9;
    platform::fillSurface(to, 1);
    platform::setTransparentColor(from, 7);
    const RECT whole = { 0, 0, 4, 4 };
    const RECT corner = { 6, 6, 10, 10 };
    platform::blitSurface(to, corner, from, whole);
    check(target.pixels[6 * 8 + 6] == 7 && target.pixels[6 * 8 + 7] == 9
              && target.pixels[7 * 8 + 7] == 7 && target.pixels[5 * 8 + 6] == 1,
          "a copy over the edge is cut off there");
    platform::fillSurface(to, 1);
    platform::blitSurface(to, whole, from, whole, true);
    check(target.pixels[0] == 1 && target.pixels[1] == 9 && target.pixels[2] == 1,
          "the transparent color is left out");
    const RECT doubled = { 0, 0, 8, 8 };
    platform::blitSurface(to, doubled, from, whole);
    check(target.pixels[1] == 7 && target.pixels[2] == 9 && target.pixels[3] == 9
              && target.pixels[4] == 7 && target.pixels[8 + 2] == 9 && target.pixels[16 + 2] == 7,
          "a scaled copy repeats pixels");
    platform::releaseSurface(from);
    platform::releaseSurface(to);
}

std::string writePcx(i32 width, i32 height, i32 planes, const std::string& rows,
                     const std::string& palette)
{
    std::string text(128, '\0');
    text[0] = 10;
    text[1] = 5;
    text[2] = 1;
    text[3] = 8;
    text[8] = static_cast<char>(width - 1);
    text[10] = static_cast<char>(height - 1);
    text[65] = static_cast<char>(planes);
    text[66] = static_cast<char>(width + (width & 1));
    char path[] = "/tmp/homm3-pcx-XXXXXX";
    i32 file = mkstemp(path);
    text += rows + palette;
    check(file >= 0 && write(file, text.data(), text.size()) == static_cast<ssize_t>(text.size()),
          "a picture to read");
    close(file);
    return path;
}

void checkPcx()
{
    // 3x2 in 256 colors: 5 5 5 (0) and 6 200 7 (0), the first a run and
    // 200 as a run of one, as every value above 0xc0 has to be.
    std::string palette(769, '\0');
    palette[0] = 12;
    palette[1 + 5 * 3] = 10;
    palette[2 + 5 * 3] = 20;
    palette[3 + 5 * 3] = 30;
    std::string path = writePcx(3, 2, 1, std::string("\xc3\x05\x00\x06\xc1\xc8\x07\x00", 8), palette);
    PcxData data;
    imgdes image;
    check(pcxinfo(utf8::View::parse(path.c_str()), &data) == 0 && data.width == 3 && data.length == 2, "its size");
    check(allocimage(&image, 3, 2, 8) == 0 && image.buffwidth == 4, "an image for it");
    check(loadpcx(utf8::View::parse(path.c_str()), &image) == 0 && flipimage(&image, &image) == 0, "it loads");
    check(memcmp(image.ibuff, "\5\5\5", 3) == 0 && memcmp(image.ibuff + 4, "\6\xc8\7", 3) == 0,
          "its rows from the top");
    check(image.palette[5].rgbRed == 10 && image.palette[5].rgbGreen == 20
              && image.palette[5].rgbBlue == 30, "its palette");
    freeimage(&image);
    unlink(path.c_str());

    // 2x1 in RGB, a plane at a time; the last run crosses two planes.
    path = writePcx(2, 1, 3, "\1\2\3\xc3\4", "");
    check(allocimage(&image, 2, 1, 24) == 0 && loadpcx(utf8::View::parse(path.c_str()), &image) == 0,
          "a picture in RGB");
    check(memcmp(image.ibuff, "\4\3\1\4\4\2", 6) == 0, "blue, green, red");
    freeimage(&image);
    unlink(path.c_str());
}

// The search for the installed game: what is missing is named, names
// match in any case, and an earlier choice is used while it is good.
void checkInstalledGame()
{
    using platform::desktop::findInstalledGame;
    using platform::desktop::InstalledGame;
    using platform::system::Ask;
    auto problem = [](const std::string& folder) {
        const auto found = InstalledGame::in(folder);
        const auto* text = std::get_if<InstalledGame::Problem>(&found);
        return text ? *text : "";
    };
    char folder[] = "/tmp/homm3-installed-XXXXXX";
    check(mkdtemp(folder) != nullptr, "a folder for the installed game");
    const std::string root = folder;
    // The usual places are below HOME, and the player may have the game.
    setenv("HOME", folder, 1);

    const std::string game = root + "/Heroes III";
    check(problem(game) == game + " is not a folder.", "no such folder");
    check(!findInstalledGame(root + "/config", Ask::Nobody), "nothing is remembered yet");
    std::filesystem::create_directories(game + "/DATA");
    std::filesystem::create_directories(root + "/config");
    for (const char* name : { "H3bitmap.lod", "H3SPRITE.LOD", "Heroes3.snd", "VIDEO.VID" })
        writeFile(game + "/DATA/" + name, "");
    check(problem(game) == game + " has no Data folder with these files of "
          "Heroes III Complete: h3ab_bmp.lod.", "a game before Complete");
    writeFile(root + "/config/installed-game", (game + "\n").c_str());
    check(!findInstalledGame(root + "/config", Ask::Nobody), "a choice that is no longer good");
    writeFile(game + "/DATA/H3ab_bmp.lod", "");
    check(problem(game + "/DATA/").empty(), "an installed Complete, named by its Data folder");
    const auto remembered = findInstalledGame(root + "/config", Ask::Nobody);
    check(remembered && remembered->folder() == game, "the remembered folder");
    std::filesystem::remove_all(root);
}

// Every host uses the same UTF-8 spelling for new files.
void checkFileNames()
{
    char folder[] = "/tmp/homm3-names-XXXXXX";
    check(mkdtemp(folder) != nullptr, "a player's folder");
    setenv("HOMM3_DATA", folder, 1);
    setenv("HOMM3_USER_DATA", folder, 1);
    setenv("HOMM3_INPUT_RECORD", "off", 1);
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    check(platform::host::startup(), "the host starts");
    check(utf8::valid("Grün.h3m") && utf8::valid("A\ufffd/🐉.h3m")
              && !utf8::valid("Gr\xfcn.h3m") && !utf8::valid("\xc0\x80"),
          "accept UTF-8 filenames only");
    const utf8::View name = "games\\НОВЫЙ Café.GM1";
    if (FILE* file = platform::openFile(name, "wb")) {
        fputs("SAVE", file);
        fclose(file);
    }
    check(platform::files::list("games\\????? Caf?.GM1").size() == 1
              && platform::files::list("games\\???? Caf?.GM1").empty(), "a wildcard matches one character");
    const auto listed = platform::files::list("games\\*.GM1");
    check(listed.size() == 1 && listed[0].name == "НОВЫЙ Café.GM1"
              && std::filesystem::exists(std::filesystem::u8path(folder) / "games" / std::filesystem::u8path("НОВЫЙ Café.GM1")),
          "a saved game has the same UTF-8 name on disk and in the listing");
    FILE* file = platform::openFile(name, "rb");
    check(file && fgetc(file) == 'S', "and read again");
    if (file)
        fclose(file);
    platform::host::shutdown();
    std::filesystem::remove_all(folder);
}

struct TestSettings final : platform::Settings {
    explicit TestSettings(utf8::View fileName = {}) : Settings(fileName) { checkUnknown(); }
    Number music = range<0, 9, 5>("audio", "music_volume");
    Number sound = range<0, 9, 5>("audio", "sound_volume");
    Flag fullscreen = field("display", "fullscreen", true);
    Flag subtitles = field("display", "subtitles", false);
    Text player = field("network", "player_name", utf8::Text{});
    Strings recent = field("files", "recent", std::vector<utf8::Text>{});
    OptionalNumber left = optionalNumber("window", "left", 0);
    NumberTable pages = numberTable("map_code_pages", "sample.h3m", 1251,
                                    [](i32 page) { return page == 0 || page == 1251; });
    Number newOption = field("other.settings", "new_option", 42);
    Decimal glow = range("lights", "glow", 0.0f, 2.5f, 0.2f);
    Decimal shade = range("lights", "shade", 0.0f, 2.5f, 1.3f);
};

template<class Field, class Value, class = void>
constexpr bool accepts = false;

template<class Field, class Value>
constexpr bool accepts<Field, Value, std::void_t<decltype(std::declval<Field&>().set(std::declval<Value>()))>> = true;

static_assert(std::is_constructible_v<TestSettings, utf8::View>);
static_assert(!std::is_constructible_v<TestSettings, const char*>);
static_assert(!std::is_constructible_v<TestSettings, std::string>);
static_assert(accepts<decltype(TestSettings::fullscreen), bool>);
static_assert(!accepts<decltype(TestSettings::fullscreen), i32>);
static_assert(accepts<decltype(TestSettings::music), i32>);
static_assert(!accepts<decltype(TestSettings::music), bool>);
static_assert(accepts<decltype(TestSettings::glow), float>);
static_assert(!accepts<decltype(TestSettings::glow), double>);
static_assert(!accepts<decltype(TestSettings::glow), i32>);
static_assert(accepts<decltype(TestSettings::player), utf8::Text>);
static_assert(!accepts<decltype(TestSettings::player), std::string>);
static_assert(!accepts<decltype(TestSettings::player), const char*>);
static_assert(!accepts<decltype(TestSettings::player), i32>);

void checkSettingWarnings(const std::string& folder)
{
    const auto recording = platform::session::startup(platform::host::userRoot());
    check(recording.has_value(), "a session log for the settings warnings");
    if (!recording)
        return;

    writeFile(folder + "warnings.toml",
              "fullscreen = false\n"
              "[audio]\n"
              "music_volume = 99\n"
              "sound_volme = 3\n"
              "[display]\n"
              "fullscreen = 'false'\n"
              "subtitels = true\n"
              "plugin_option = 8\n"
              "[files]\n"
              "recent = ['Maps/Gem.h3m',\n"
              "          42]\n"
              "[map_code_pages]\n"
              "\"a.b.h3m\" = 1251\n"
              "\"bad.h3m\" = true\n"
              "\"unknown.h3m\" = 9876\n"
              "\"auto.h3m\" = 0\n"
              "[window]\n"
              "left = 1.5\n"
              "[netwrok]\n"
              "player_name = 'Terry'\n"
              "[lights]\n"
              "glow = 2.6\n"
              "shade = '1'\n");
    TestSettings settings("warnings.toml");
    check(settings.music.get() == 5 && settings.fullscreen.get() && !settings.left.get()
              && settings.recent.get() == std::vector<utf8::Text>{ "Maps/Gem.h3m" }
              && settings.pages.get("a.b.h3m") == 1251 && settings.pages.get("auto.h3m") == 0
              && !settings.pages.get("unknown.h3m"), "only invalid values fall back");
    settings.music.set(4);
    check(settings.save() && settings.toToml().find("plugin_option = 8") != std::string::npos
              && settings.toToml().find("subtitels = true") != std::string::npos,
          "unknown entries survive a save without applying suggestions");

    std::ifstream input(std::filesystem::path(*recording).parent_path() / "session.log");
    const std::string log(std::istreambuf_iterator<char>(input), {});
    auto warned = [&](const char* text) { return log.find(text) != std::string::npos; };
    check(warned("warnings.toml:3: warning: audio.music_volume must be an integer from 0 to 9, got 99. Using 5.")
              && warned("warnings.toml:6: warning: display.fullscreen must be true or false")
              && warned("warnings.toml:11: warning: files.recent")
              && warned("warnings.toml:14: warning: map_code_pages.\"bad.h3m\"")
              && warned("warnings.toml:15: warning: map_code_pages.\"unknown.h3m\" has unsupported value 9876")
              && warned("warnings.toml:18: warning: window.left")
              && warned("warnings.toml:22: warning: lights.glow must be a number from 0 to 2.5, got 2.6. Using 0.2.")
              && warned("warnings.toml:23: warning: lights.shade must be a number from 0 to 2.5, got a string. Using 1.3."),
          "bad values, optional numbers and individual list entries have source lines");
    check(log.find("warnings.toml:1:") < log.find("warnings.toml:3:")
              && log.find("warnings.toml:3:") < log.find("warnings.toml:4:")
              && log.find("warnings.toml:4:") < log.find("warnings.toml:6:"), "warnings follow the input lines");
    check(warned("Unknown setting 'fullscreen'. Did you mean 'display.fullscreen'?")
              && warned("Unknown setting 'audio.sound_volme'. Did you mean 'audio.sound_volume'?")
              && warned("Unknown setting 'display.subtitels'. Did you mean 'display.subtitles'?")
              && warned("Unknown section 'netwrok'. Did you mean 'network'?"),
          "suggestions cover a missing letter, transposed letters and a misplaced key");
    check(warned("Unknown setting 'display.plugin_option'.") && !warned("plugin_option'. Did you mean")
              && !warned("a.b.h3m") && !warned("Using 4.") && !warned("new_option"),
          "no guess for unrelated names and no warnings for map names, later changes or omitted options");
}

void checkDecimals(const std::string& folder)
{
    auto has = [](const std::string& text, const char* part) { return text.find(part) != std::string::npos; };
    const std::string defaults = TestSettings{}.toToml();
    check(has(defaults, "glow = 0.2  # 0 to 2.5\n") && has(defaults, "shade = 1.3  # 0 to 2.5\n"),
          "a template has short decimals and their limits");

    const std::string path = folder + "decimals.toml";
    writeFile(path, "[lights]\nglow = 1\nshade = 0.7\n[other]\nprecise = 0.1\n");
    TestSettings settings("decimals.toml");
    check(settings.glow.get() == 1.0f && settings.shade.get() == 0.7f, "a whole number is a decimal too");
    check(has(settings.toToml(), "glow = 1\n"), "and stays as the player wrote it");
    settings.glow.set(0.3f);
    check(settings.glow.get() == 0.3f && has(settings.toToml(), "glow = 0.3\n")
              && has(settings.toToml(), "shade = 0.7\n") && has(settings.toToml(), "precise = 0.1\n"),
          "decimals are written in their short form");
    settings.glow.set(2.0f);
    check(has(settings.toToml(), "glow = 2.0\n"), "a whole decimal keeps its point");
    settings.glow.set(2.6f);
    check(settings.glow.get() == 0.2f, "a decimal outside the limits falls back to the default");
    check(settings.save() && TestSettings("decimals.toml").shade.get() == 0.7f, "decimals survive a save");

    writeFile(path, "[lights]\nglow = nan\nshade = inf\n[other]\nprecise = 3.141592653589793\n");
    TestSettings precise("decimals.toml");
    check(precise.glow.get() == 0.2f && precise.shade.get() == 1.3f, "a decimal has to be finite");
    check(has(precise.toToml(), "precise = 3.141592653589793"), "an unknown setting keeps all its digits");
}

void checkSettings(const std::string& folder)
{
    const std::string path = folder + "settings.toml";
    writeFile(path,
              "# A file edited by hand\n"
              "[audio]\nmusic_volume = 3\nsound_volume = 4294967296\n"
              "[display]\nfullscreen = false\nsubtitles = 1\n"
              "[network]\nplayer_name = 'Игрок'\n"
              "[other]\nuntouched = -7\n");
    TestSettings game("settings.toml");
    check(game.music.get() == 3 && game.sound.get() == 5 && !game.fullscreen.get() && !game.subtitles.get()
              && game.player.get() == "Игрок",
          "typed TOML values and the defaults for an out-of-range integer and a mistyped switch");

    // A field added to the declaration needs no corresponding generator code.
    const std::string defaults = TestSettings{}.toToml();
    writeFile(folder + "defaults.toml", defaults.c_str());
    TestSettings generated("defaults.toml");
    const std::string newEntry = "new_option = " + std::to_string(game.newOption.initial);
    check(defaults.find("[\"other.settings\"]\n" + newEntry) != std::string::npos
              && defaults.find("# 0 to 9") != std::string::npos
              && generated.newOption.get() == game.newOption.get() && generated.music.get() == game.music.initial
              && !generated.left.get() && !generated.pages.get("sample.h3m"),
          "a new field has the same default at runtime and in the template, examples stay inactive");

    game.music.set(10);
    check(game.music.get() == game.music.initial, "an invalid volume falls back to the declared default");
    game.music.set(7);
    game.fullscreen.set(true);
    game.pages.set("a.b.h3m", 1251);
    check(game.save(), "save the profile");
    std::ifstream saved(path, std::ios::binary);
    const std::string updated(std::istreambuf_iterator<char>(saved), {});
    saved.close();
    check(updated.find(newEntry) != std::string::npos, "a partial profile gains the new option on save");
    TestSettings next("settings.toml");
    check(next.music.get() == 7 && next.fullscreen.get() && next.pages.get("a.b.h3m") == 1251
              && next.toToml().find("untouched = -7") != std::string::npos,
          "the next run sees the whole group, literal map names and unrelated settings");

    // A failed replacement leaves the complete file intact.
    std::filesystem::create_directory(path + ".new");
    game.music.set(9);
    check(!game.save() && TestSettings("settings.toml").music.get() == 7,
          "a failed replacement keeps the last complete file");
    std::filesystem::remove(path + ".new");
    check(game.save() && TestSettings("settings.toml").music.get() == 9,
          "the next save retries a failed write");

    const std::vector<utf8::Text> maps = { "Maps\\Gem.h3m", "/Maps/Grün \"1\".h3m" };
    errno = EACCES;  // A missing profile must be writable regardless of an earlier error.
    TestSettings editor("map-editor.toml");
    TestSettings campaign("campaign-editor.toml");
    editor.recent.set(maps);
    editor.left.set(std::optional<i32>(-1200));
    campaign.recent.set({ "Maps/Queen.h3c" });
    check(editor.save() && campaign.save(), "each editor saves its own settings");
    TestSettings opened("map-editor.toml");
    check(opened.recent.get() == maps && opened.left.get() == -1200
              && TestSettings("campaign-editor.toml").recent.get() == std::vector<utf8::Text>{ "Maps/Queen.h3c" }
              && TestSettings("settings.toml").music.get() == 9,
          "both recent file lists and the game survive independent saves");

    writeFile(path, "[unfinished\n");
    TestSettings broken("settings.toml");
    broken.music.set(5);
    check(!broken.save(), "a parse error prevents writing defaults over a broken file");
    std::ifstream file(path, std::ios::binary);
    std::string line;
    check(std::getline(file, line) && line == "[unfinished", "the player can still fix that file");

    checkDecimals(folder);
    checkSettingWarnings(folder);
}

// Language folders and map names use the same UTF-8 spelling
// in directory listings and on disk.
void checkProfilePaths(const std::string& root)
{
    const std::string folder = root + "/game/languages/Café";
    std::filesystem::create_directories(std::filesystem::u8path(folder));
    writeFile(folder + "/pack.ini", "name=French\n");
    writeFile(root + "/game/Maps/Grün.h3m", "MAP");
    const auto packs = platform::files::list("languages\\Caf*");
    const auto maps = platform::files::list("Maps\\Gr*.h3m");
    check(packs.size() == 1 && packs[0].name == "Café", "a pack folder ending in an accented letter");
    check(maps.size() == 1 && maps[0].name == "Grün.h3m", "a map name in UTF-8");
    check(platform::fileExists("languages\\Café\\pack.ini") && platform::fileExists("Maps\\Grün.h3m"),
          "an accented letter before the separator and in a filename");
}

// An editor gets paths from the system's dialogs, and agrees with a second one
// who writes a file.
void checkEditorStart()
{
    char name[] = "/tmp/homm3-editor-XXXXXX";
    check(mkdtemp(name) != nullptr, "a folder for an editor");
    const std::string root = name;
    std::filesystem::create_directories(root + "/game/Maps");
    writeFile(root + "/game/Maps/Arrogance.h3m", "MAP");
    setenv("HOMM3_DATA", (root + "/game").c_str(), 1);
    setenv("HOMM3_USER_DATA", (root + "/player").c_str(), 1);
    check(platform::host::startup(platform::host::Program::Editor), "an editor starts");
    checkProfilePaths(root);
    // A system that finds a name in any case keeps the one it was asked for.
    check(std::filesystem::equivalent(platform::systemPathOf("maps\\arrogance.h3m").bytes(), root + "/game/Maps/Arrogance.h3m"),
          "the system's name of an installed map");
    check(platform::playersFolder("Maps").bytes() == root + "/player/Maps" && std::filesystem::is_directory(root + "/player/Maps"),
          "the player's own folder is made");
    check(platform::systemPathOf("Maps\\new.h3m").bytes() == root + "/player/Maps/new.h3m", "a new map goes there");
    check(platform::gamePathOf("C:\\Maps\\Gem.h3c") == "/C:/Maps/Gem.h3c" && platform::gamePathOf("/maps/Gem.h3c") == "/maps/Gem.h3c",
          "the game path of a file that the system names");
    check(platform::systemPathOf("/C:/no/Gem.h3c") == "C:/no/Gem.h3c" && platform::systemPathOf("/C:") == "C:/", "and back");
    // On Windows this one has a drive.
    const auto map = platform::gamePathOf(utf8::Text::fromBytes(std::filesystem::absolute(root + "/game/Maps/Arrogance.h3m").u8string()));
    FILE* file = platform::openFile(map, "rb");
    check(file && fgetc(file) == 'M', "a file is read by its whole path");
    if (file)
        fclose(file);
    check(platform::fileIsInstalled(map) && platform::fileIsInstalled("maps\\arrogance.h3m")
              && !platform::fileIsInstalled("Maps\\new.h3m"),
          "and is the installed game's");
    check(platform::holdFile("held.lock") && std::filesystem::exists(root + "/player/held.lock"), "a file is held");
    check(!platform::holdFile("held.lock"), "only once");

    checkSettings(root + "/player/");
    platform::host::shutdown();
    // Windows keeps the held file until the program ends.
    std::error_code error;
    std::filesystem::remove_all(root, error);
}

i32 main()
{
    checkRandom();
    checkPaths();
    checkReplayFormat();
    checkRects();
    checkSurfaces();
    checkPcx();
    checkInstalledGame();
    checkFileNames();
    checkEditorStart();
    if (g_failures) {
        fprintf(stderr, "%d checks failed\n", g_failures);
        return 1;
    }
    printf("platform checks passed\n");
    return 0;
}
