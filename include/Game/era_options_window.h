#ifndef HOMM3_ERA_OPTIONS_WINDOW_H
#define HOMM3_ERA_OPTIONS_WINDOW_H

#include <string>

namespace Era {
// The launcher selects rules. The game shows the selection of the menu
// or the running scenario, including when a save overrides the launcher.
void showRuleBook();
const char* ruleBookTitle();
std::string ruleBookText(unsigned& count);
std::string featureDescription(const std::string& header);
}
#endif
