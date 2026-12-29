#ifndef HOMM3_ERA_OPTIONS_WINDOW_H
#define HOMM3_ERA_OPTIONS_WINDOW_H

#include <string>

// WoG's options window, "wog native dialogs.era". Before a game it changes the choice of the
// scripts for the next one, in era.cfg. During a game it only shows what the map has.
namespace Era {
void wogOptions();
// Its text on the buttons that open it.
const char* wogOptionsName();
// V2 presents the effective profile read-only, including on a loaded map.
std::string ruleBookText(unsigned& count);
std::string featureDescription(const std::string& header);
// Used for option names, hints, descriptions and the query alike.
std::wstring optionSearchText(const std::string& text, unsigned page);
}
#endif
