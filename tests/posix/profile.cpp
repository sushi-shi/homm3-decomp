// Whose saved games the Switch uses (src/Platform/Switch/Profile.cpp), with
// users of the test's own.
#include <switch.h>

#include <cstdio>
#include <string>

#include "../../src/Platform/Switch/Profile.h"

FakeUsers g_users;

namespace {

i32 g_failures = 0;

const AccountUid kAnna = { { 0x1234, 0xabcdef0000000001 } };
const AccountUid kBen = { { 0x5678, 2 } };
const char kAnnasId[] = "abcdef00000000010000000000001234";
const char kBensId[] = "00000000000000020000000000005678";

// id is empty where no profile is expected.
void expect(const std::string& id, i32 asked, const char* what)
{
    const auto profile = platform::console::chooseProfile();
    const std::string got = profile ? profile->id : "";
    if (got != id || g_users.asked != asked || g_users.open != 0) {
        std::fprintf(stderr, "FAIL: %s: got \"%s\", asked %d times, %d left open\n", what, got.c_str(),
                     g_users.asked, g_users.open);
        ++g_failures;
    }
}

void setUsers(s32 count)
{
    g_users = {};
    g_users.count = count;
    g_users.all[0] = kAnna;
    g_users.all[1] = kBen;
}

}

i32 main()
{
    setUsers(2);
    g_users.preselected = kBen;
    expect(kBensId, 0, "the one that the console asked for");
    setUsers(1);
    expect(kAnnasId, 0, "the only one");
    setUsers(2);
    g_users.chosen = kBen;
    expect(kBensId, 1, "the one that the player chooses");
    setUsers(2);
    expect("", 1, "the player closes the window");
    setUsers(1);
    g_users.works = false;
    expect("", 0, "the console does not tell");

    setUsers(1);
    g_users.nickname = std::string(40, 'a');
    const auto profile = platform::console::chooseProfile();
    if (!profile || profile->nickname != std::string(32, 'a')) {
        std::fprintf(stderr, "FAIL: a nickname that fills its field\n");
        ++g_failures;
    }
    if (g_failures == 0)
        std::puts("profile: passed");
    return g_failures ? 1 : 0;
}
