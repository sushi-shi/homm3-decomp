#include "era_options_window.h"
#include "era_rule_host.h"

namespace RuleTests {

static void book()
{
    const std::string start = saved();
    unsigned count = 0;
    const std::string text = Era::ruleBookText(count);
    check(count == 3 && !strcmp(Era::ruleBookTitle(), "Active rules"),
          "in-game help lists just the selected pack features");
    check(text.find("{Workforce}") != std::string::npos && text.find("{Project Credit}") != std::string::npos &&
          text.find("{Careers}") == std::string::npos, "selected names only");
    const Era::Rules::Api* api = Era::Rules::catalogue();
    for (unsigned i = 0; api && i < count; ++i) {
        const char* header = NULL;
        const char* name = api->game->selected(api->session, i, &header);
        const std::string description = header ? Era::featureDescription(header) : "";
        check(name && !description.empty() && text.find(description) != std::string::npos,
              "each rule shows its actual launcher description");
    }
    check(text.find("experience icon") != std::string::npos && text.find("gold income") != std::string::npos,
          "include controls only for attached services");
    check(Era::featureDescription("{\"description\":\"{words}\\nonly\"}") == " words  only",
          "metadata cannot inject font controls into the game");
    check(saved() == start, "reading the rules changes no state");
}
}
