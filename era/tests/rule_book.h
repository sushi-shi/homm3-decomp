#include "era_options_window.h"

namespace RuleTests {

static void book()
{
    const std::string start = saved();
    unsigned count = 0;
    const std::string text = Era::ruleBookText(count);
    check(count == 3 && !strcmp(Era::wogOptionsName(), "Active rules"),
          "in-game help lists just the selected pack features");
    check(text.find("{Workforce}") != std::string::npos &&
          text.find("Peasant earns five gold") != std::string::npos &&
          text.find("{Project Credit}") != std::string::npos && text.find("{Careers}") == std::string::npos,
          "each rule shows its actual launcher description");
    check(text.find("experience icon") != std::string::npos && text.find("gold income") != std::string::npos,
          "include controls only for attached services");
    check(Era::featureDescription("{\"description\":\"{words}\\nonly\"}") == " words  only",
          "metadata cannot inject font controls into the game");
    check(saved() == start, "reading the rules changes no state");
}
}
