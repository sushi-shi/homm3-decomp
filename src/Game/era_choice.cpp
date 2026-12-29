#include "platform.h"
#include "abstractfile.h"
#include "era.h"
#include "era_choice.h"
#include "bridge.h"
#include "era_rule_host.h"
#include <string.h>

namespace Era {

const unsigned LongestChoice = 64 * 1024;    // profile size accepted by the linker

std::string presentChoice()
{
    const Rules::Api* api = Rules::active();
    if (!api)
        return "";

    std::string choice;
    for (unsigned i = 0; ; ++i) {
        const char* name = api->game->selected(api->session, i, NULL);
        if (!name)
            break;
        choice += name;
        choice += " 1\n";
    }
    // A linked profile with no enabled features still has a runtime to
    // restore. A comment distinguishes it from a plain Complete save.
    return choice.empty() ? "#\n" : choice;
}

bool saveChoice(TAbstractFile* out)
{
    const std::string choice = presentChoice();
    const unsigned size = choice.size();
    if (size > LongestChoice) {
        report("The rule selection is too long for a saved game");
        return false;
    }
    return out->write(&size, sizeof(size)) == sizeof(size) && (!size || out->write(choice.data(), size) == size);
}

bool loadChoice(TAbstractFile* in, std::string& saved)
{
    saved.erase();
    unsigned size;
    if (in->read(&size, sizeof(size)) != sizeof(size) || size > LongestChoice) {
        report("The rule selection in this saved game is damaged");
        return false;
    }
    if (!size)
        return true;
    std::string choice(size, '\0');
    if (in->read(&choice[0], size) != size || memchr(choice.data(), 0, size)) {
        report("Invalid or incomplete rule selection in this saved game");
        return false;
    }
    if (network()) {
        report("The rules of this saved game do not run in a network game.");
        return true;
    }
    if (!installed()) {
        report("This saved game requires a rule pack");
        return false;
    }
    // The same linker validates both new and saved profiles. Removing a
    // missing rule here would change the identity of the state to restore.
    saved.swap(choice);
    return true;
}
}
