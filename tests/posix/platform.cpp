// Checks of the platform layer and the Win32 shim that need no game
// data: the Microsoft random sequence, game path resolution and the
// Microsoft runtime names.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <string>
#include <thread>
#include <vector>

#include "Platform/File.h"
#include "Platform/Random.h"
#include "Platform/Win32Shim/msvcrt.h"

namespace {

int g_failures = 0;

void check(bool passed, const std::string& what)
{
    if (!passed) {
        fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

std::vector<int> draws(int count)
{
    std::vector<int> values;
    for (int i = 0; i < count; ++i)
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
    const std::vector<int> seedOne = { 41, 18467, 6334, 26500, 19169, 15724, 11478, 29358, 26962, 24464 };
    const std::vector<int> seedZero = { 38, 7719, 21238, 2437, 8855, 11797, 8365, 32285, 10450, 30612 };

    std::vector<int> fresh;
    std::thread([&fresh] { fresh = draws(10); }).join();
    check(fresh == seedOne, "a new thread starts with seed 1");

    platform::msvcSrand(0);
    check(draws(10) == seedZero, "seed 0");
    std::vector<int> other;
    std::thread([&other] { other = draws(1); }).join();
    check(other == std::vector<int>(1, 41), "a thread's seed leaves other threads alone");
    platform::msvcSrand(1);
    check(draws(10) == seedOne, "seed 1 restarts the default sequence");

    platform::msvcSrand(0xffffffffu);
    check(platform::msvcRand() == 0x23, "seed 0xffffffff wraps");
    platform::msvcSrand(0x80000000u);
    check(platform::msvcRand() == 0x26, "the mask drops bit 31");

    platform::msvcSrand(12345);
    bool inRange = true;
    for (int i = 0; i < 100000; ++i) {
        const int value = platform::msvcRand();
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
    char buffer[4096];
    *found = platform::resolvePath(path.c_str(), buffer, sizeof(buffer));
    return buffer;
}

//     root/Data/H3bitmap.lod
//     root/twins/abc
//     root/twins/ABC
void checkPaths()
{
    const char* temporary = getenv("TMPDIR");
    std::string pattern = std::string(temporary && *temporary ? temporary : "/tmp") + "/homm3-paths-XXXXXX";
    std::vector<char> name(pattern.begin(), pattern.end());
    name.push_back(0);
    if (!mkdtemp(name.data())) {
        check(false, "a temporary directory");
        return;
    }
    const std::string root = name.data();
    mkdir((root + "/Data").c_str(), 0700);
    mkdir((root + "/twins").c_str(), 0700);
    writeFile(root + "/Data/H3bitmap.lod", "LOD");
    writeFile(root + "/twins/abc", "lower");
    writeFile(root + "/twins/ABC", "upper");

    bool found = false;
    check(resolved(root + "\\DATA\\h3bitmap.lod", &found) == root + "/Data/H3bitmap.lod" && found,
          "backslashes and letter case");
    check(resolved(root + "//data/", &found) == root + "/Data/" && found,
          "a repeated separator and a trailing one");
    check(resolved(root + "/DATA/Saved.gm1", &found) == root + "/Data/Saved.gm1" && !found,
          "a new name keeps its spelling");
    check(resolved(root + "/missing/DATA", &found) == root + "/missing/DATA" && !found,
          "nothing after a missing directory is matched");
    check(resolved(root + "/twins/abc", &found) == root + "/twins/abc" && found,
          "the exact spelling wins");
    check(resolved(root + "/twins/Abc", &found) == root + "/twins/Abc" && !found,
          "two spellings that differ only in case are ambiguous");
    char small[8];
    check(!platform::resolvePath((root + "/Data").c_str(), small, sizeof(small)),
          "a result that does not fit");

    FILE* file = platform::openFile((root + "\\data\\H3BITMAP.LOD").c_str(), "rb");
    char text[4] = { 0 };
    check(file && fread(text, 1, 3, file) == 3 && strcmp(text, "LOD") == 0,
          "openFile reads through a game path");
    if (file)
        fclose(file);
    file = platform::openFile((root + "\\DATA\\Saved.gm1").c_str(), "wb");
    check(file != nullptr, "openFile creates a file in a resolved directory");
    if (file)
        fclose(file);
    struct stat status;
    check(stat((root + "/Data/Saved.gm1").c_str(), &status) == 0, "the new file is in Data");

    unlink((root + "/Data/Saved.gm1").c_str());
    unlink((root + "/Data/H3bitmap.lod").c_str());
    unlink((root + "/twins/abc").c_str());
    unlink((root + "/twins/ABC").c_str());
    rmdir((root + "/Data").c_str());
    rmdir((root + "/twins").c_str());
    rmdir(root.c_str());
}

int sign(int value)
{
    return value < 0 ? -1 : value > 0 ? 1 : 0;
}

void checkRuntimeNames()
{
    check(_stricmp("h3bitmap.lod", "H3BITMAP.LOD") == 0, "stricmp ignores case");
    check(sign(_stricmp("A_B", "AAB")) < 0, "stricmp sorts '_' before the letters, as a LOD directory");
    check(_stricmp("abc", "ABE") == 'c' - 'e', "stricmp returns the difference of the folded bytes");
    check(sign(stricmp("ab", "abc")) < 0 && sign(_strcmpi("abc", "ab")) > 0, "a prefix sorts first");
    check(sign(_stricmp("\xe9", "\xc9")) > 0, "bytes above 0x7f are not folded");

    char buffer[_MAX_PATH];
    check(_fullpath(buffer, "/games/h3/./maps/..\\DATA\\", sizeof(buffer)) != nullptr
              && strcmp(buffer, "/games/h3/DATA/") == 0,
          "_fullpath removes . and .. and keeps the trailing separator");
    char directory[4096];
    if (getcwd(directory, sizeof(directory))) {
        check(_fullpath(buffer, ".\\DATA\\", sizeof(buffer)) != nullptr
                  && std::string(buffer) == std::string(directory) + "/DATA/",
              "_fullpath starts a relative path at the current directory");
    }
    char small[4];
    check(_fullpath(small, "/games/h3", sizeof(small)) == nullptr, "_fullpath of a result that does not fit");
}

}

int main()
{
    checkRandom();
    checkPaths();
    checkRuntimeNames();
    if (g_failures) {
        fprintf(stderr, "%d checks failed\n", g_failures);
        return 1;
    }
    printf("platform checks passed\n");
    return 0;
}
