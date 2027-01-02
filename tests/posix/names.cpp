// The order of names and texts (text_compare.h) and the absolute form of game
// paths (Platform/File.h), with no game data.
//
// The original called the Microsoft runtime for both: stricmp, strnicmp and
// _fullpath. File names, sorted lists and saved games depend on what they
// gave, so the expected values are the runtime's, written out.
#include <stdio.h>

#include <algorithm>
#include <string>

#include "Platform/File.h"
#include "text_compare.h"

namespace {

i32 g_failures = 0;

void check(bool passed, const std::string& what)
{
    if (!passed) {
        fprintf(stderr, "FAIL: %s\n", what.c_str());
        ++g_failures;
    }
}

i32 sign(i32 value)
{
    return value < 0 ? -1 : value > 0 ? 1 : 0;
}

struct Order {
    const char* left;
    const char* right;
    i32 order;
};

const Order kOrders[] = {
    { "", "", 0 },
    { "", "a", -1 },
    { "h3bitmap.lod", "H3BITMAP.LOD", 0 },
    { "AVXPRSN0.def", "avxprsn1.DEF", -1 },
    { "cs_walk", "CS_WALK", 0 },
    // A shorter name comes first.
    { "ab", "abc", -1 },
    { "ABC", "ab", 1 },
    { "1.0", "1.0", 0 },
    { "1.0", "1.00", -1 },
    { "1.10", "1.2", -1 },
    // The six characters between Z and a come before every letter, as in the
    // directories of the archives.
    { "A_B", "AAB", -1 },
    { "a_b", "aZb", -1 },
    { "AB[", "aba", -1 },
    { "ab`", "ABA", -1 },
    { "ab@", "AB_", -1 },
    { "ab{", "ABZ", 1 },
    // A byte above 127 comes after ASCII and has no other case: 1252's e and
    // E with an acute accent, 1251's small and capital a.
    { "\xe9", "\xc9", 1 },
    { "\xc9", "\xe9", -1 },
    { "\xe0", "\xc0", 1 },
    { "\x80", "z", 1 },
    { "z", "\xff", -1 },
    // The second byte of a double-byte character can be a letter's.
    { "\xa5\x41", "\xa5\x61", 0 },
    { "\xa5\x41", "\xa5\x62", -1 },
};

struct CountedOrder {
    const char* left;
    const char* right;
    size_t count;
    i32 order;
};

const CountedOrder kCountedOrders[] = {
    { "AUTOSAVE.GM1", "autosave.", 9, 0 },
    { "AUTOSAV2.GM1", "AUTOSAVE.", 9, -1 },
    { "autosave", "AUTOSAVE.", 9, -1 },
    { "RMT0.h3m", "rmt", 3, 0 },
    { "RM", "RMT", 3, -1 },
    { "RMU", "RMT", 3, 1 },
    { "fed.eciton", "FED", 3, 0 },
    // Equal texts that end before the count, and a difference after it.
    { "abc", "ABC", 12, 0 },
    { "abcd", "abcE", 3, 0 },
    { "abcd", "abcE", 4, -1 },
    { "a", "b", 0, 0 },
    { "\xe9", "\xc9", 1, 1 },
    { "a_", "aB", 2, -1 },
};

std::string quoted(const char* left, const char* right)
{
    return std::string("\"") + left + "\" and \"" + right + "\"";
}

void checkOrder()
{
    for (const Order& row : kOrders) {
        const std::string what = quoted(row.left, row.right);
        check(sign(compareIgnoringCase(row.left, row.right)) == row.order, what);
        check(sign(compareIgnoringCase(row.right, row.left)) == -row.order, what + ", exchanged");
    }
    for (const CountedOrder& row : kCountedOrders) {
        const std::string what =
            quoted(row.left, row.right) + " to " + std::to_string(row.count);
        check(sign(compareIgnoringCase(row.left, row.right, row.count)) == row.order, what);
        check(sign(compareIgnoringCase(row.right, row.left, row.count)) == -row.order,
              what + ", exchanged");
    }
    // Of all bytes only the 26 letters have another that is equal.
    i32 pairs = 0;
    for (i32 left = 1; left < 256; ++left) {
        for (i32 right = left + 1; right < 256; ++right) {
            const char texts[2][2] = { { static_cast<char>(left), 0 }, { static_cast<char>(right), 0 } };
            if (compareIgnoringCase(texts[0], texts[1]) == 0) {
                check(left >= 'A' && left <= 'Z' && right == left + 32, "bytes that are equal");
                ++pairs;
            }
        }
    }
    check(pairs == 26, "every letter is equal to its other case");
}

// The runtime's results in the folder C:\HEROES3, which is the game's at its
// start. The game gets them with slashes.
struct Absolute {
    utf8::View path;
    const char* absolute;
};

const Absolute kAbsolutes[] = {
    { "", "C:\\HEROES3" },
    { ".\\DATA\\", "C:\\HEROES3\\DATA\\" },
    { ".\\languages", "C:\\HEROES3\\languages" },
    { "DATA", "C:\\HEROES3\\DATA" },
    { "DATA//h3bitmap.lod", "C:\\HEROES3\\DATA\\h3bitmap.lod" },
    { "Maps\\..\\DATA\\", "C:\\HEROES3\\DATA\\" },
    { "Maps\\.", "C:\\HEROES3\\Maps" },
    { ".", "C:\\HEROES3" },
    { ".\\", "C:\\HEROES3\\" },
    { "..", "C:\\" },
    { "..\\..\\DATA", "C:\\DATA" },
    { "C:\\HEROES3\\.\\DATA\\", "C:\\HEROES3\\DATA\\" },
    { "D:\\games\\..\\h3\\", "D:\\h3\\" },
};

void checkAbsolutePaths()
{
    for (const Absolute& row : kAbsolutes) {
        std::string expected = row.absolute;
        std::replace(expected.begin(), expected.end(), '\\', '/');
        const std::string result = platform::absolutePath(row.path).bytes();
        check(result == expected, std::string(row.path.bytes()) + " is " + result);
    }
    // A path of the host, which the original never had, stays one.
    check(platform::absolutePath("/games/h3/./maps/..\\DATA\\") == "/games/h3/DATA/",
          "a path of the host");
    check(platform::absolutePath("/") == "/", "the host's root");
    check(platform::absolutePath("languages\\Café\\pack.ini") == "C:/HEROES3/languages/Café/pack.ini",
          "a separator after a UTF-8 component");
    const std::string deep = "/" + std::string(300, 'a') + "/";
    check(platform::absolutePath(utf8::View::parse(deep.c_str())).bytes() == deep, "a path longer than Windows' 260");
}

}

i32 main()
{
    checkOrder();
    checkAbsolutePaths();
    if (g_failures) {
        fprintf(stderr, "%d checks failed\n", g_failures);
        return 1;
    }
    printf("name checks passed\n");
    return 0;
}
