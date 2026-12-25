#include "Profile.h"

#include "fixed_ints.h"

#include <switch.h>

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace platform::console {
namespace {

bool succeeds(Result result, const char* what)
{
    if (R_FAILED(result))
        std::fprintf(stderr, "[homm3] %s: error 0x%x\n", what, static_cast<unsigned>(result));
    return !R_FAILED(result);
}

std::optional<AccountUid> chooseUser()
{
    AccountUid user = {};
    // It fails when nobody was asked, which is no error.
    if (!R_FAILED(accountGetPreselectedUser(&user)) && accountUidIsValid(&user))
        return user;

    AccountUid all[ACC_USER_LIST_SIZE] = {};
    s32 count = 0;
    if (succeeds(accountListAllUsers(all, ACC_USER_LIST_SIZE, &count), "the list of profiles") && count == 1)
        return all[0];

    const PselUserSelectionSettings settings = {};
    user = {};
    if (succeeds(pselShowUserSelector(&user, &settings), "no profile was chosen") && accountUidIsValid(&user))
        return user;
    return std::nullopt;
}

std::string nicknameOf(AccountUid user)
{
    AccountProfile profile;
    if (!succeeds(accountGetProfile(&profile, user), "the profile"))
        return "";
    AccountProfileBase base = {};
    const bool told = succeeds(accountProfileGet(&profile, nullptr, &base), "the profile's name");
    accountProfileClose(&profile);
    if (!told)
        return "";
    // It may fill its field without a zero at the end.
    return std::string(base.nickname, std::find(base.nickname, std::end(base.nickname), '\0'));
}

}

std::optional<Profile> chooseProfile()
{
    if (!succeeds(accountInitialize(AccountServiceType_Application), "the console's profiles"))
        return std::nullopt;
    std::optional<Profile> chosen;
    if (const std::optional<AccountUid> user = chooseUser()) {
        char id[33];
        std::snprintf(id, sizeof(id), "%016llx%016llx", static_cast<unsigned long long>(user->uid[1]),
                      static_cast<unsigned long long>(user->uid[0]));
        chosen = Profile { id, nicknameOf(*user) };
    }
    accountExit();
    return chosen;
}

}
