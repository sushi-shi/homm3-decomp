#include "platform.h"
#include "includes.h"
#include "bridge.h"
#include "era_frame.h"
#include "era_options_window.h"
#include "era_profile.h"
#include "era_rule_host.h"
#include "inputmgr.h"
#include "smackmgr.h"
#include "textscroller.h"

#include <stdio.h>

namespace Era {

const char* ruleBookTitle()
{
    return "Active rules";
}

std::string ruleBookText(unsigned& count)
{
    count = 0;
    const Rules::Api* api = Rules::catalogue();
    if (!api)
        return "No rule profile is active.";
    std::string text;
    bool training = false, bank = false;
    for (unsigned k = 0; k < api->triggerCount; ++k) {
        const Rules::Source source = api->triggers[k].source;
        training |= source == Rules::Training;
        bank |= source == Rules::Market || source == Rules::Project;
    }
    if (training)
        text += "{Training}  Click the experience icon on a hero's sheet.\n";
    if (bank)
        text += "{Marketplace}  Click the gold income in a town with a Marketplace.\n";
    for (;;) {
        const char* header;
        const char* id = api->game->selected(api->session, count, &header);
        if (!id)
            break;
        ++count;
        std::string name = id;
        for (unsigned j = 0; j < name.size(); ++j) {
            if (name[j] == '_')
                name[j] = ' ';
            else if ((!j || name[j-1] == ' ') && name[j] >= 'a' && name[j] <= 'z')
                name[j] = char(name[j] - 'a' + 'A');
        }
        if (!text.empty())
            text += "\n";
        text += "{" + name + "}\n" + featureDescription(header) + "\n";
    }
    return count ? text : "This profile has no active rules.";
}

// +------------------------------------------+
// |             Active rules                 |
// |   Training  Click ...                ^   |
// |   Marketplace  Click ...             #   |
// |                                      |   |
// |   Rule name                          |   |
// |   What the player can do             v   |
// |   Selection guidance             [OK]    |
// +------------------------------------------+
class RuleBook : public FrameWindow {
public:
    RuleBook(const std::string& text, unsigned count) : FrameWindow(-1, -1, 608, 504)
    {
        frame(0, false);
        char title[80];
        sprintf(title, "%s  (%u)", running() ? "Rules of this scenario" : ruleBookTitle(), count);
        append(new textWidget(30, 22, 548, 32, title, "bigfont.fnt", font::HEADING, 1,
                              font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED));
        append(new type_text_scroller(text.c_str(), 36, 68, 536, 350, "medfont.fnt", font::PRIMARY, slider::BROWN));
        const char* help = running() ? "These rules stay with this save." :
            "Choose rules in the launcher before starting a new game.";
        append(new textWidget(36, 444, 440, 32, help, "smalfont.fnt", font::PRIMARY, 2, font::VERT_CENTER_JUSTIFIED));
        okay(504, 444, DIALOG_RETURN_ACCEPT, "iOKAY.def", KEYCODE_ESCAPE);
        static_cast<button*>(GetWidget(DIALOG_RETURN_ACCEPT))->set_hotkey(KEYCODE_ENTER);
    }
    void run() { show(); }
};

void showRuleBook()
{
    unsigned count;
    const std::string text = ruleBookText(count);
    VideoPause();
    RuleBook(text, count).run();
    VideoResume();
}
}
