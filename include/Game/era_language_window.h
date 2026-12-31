#ifndef HOMM3_ERA_LANGUAGE_WINDOW_H
#define HOMM3_ERA_LANGUAGE_WINDOW_H
#include <string>

// ERA_LocaleManager.era: the list of the languages that opens beside an entry of the menus or
// of the system options.
namespace Era {
// What the entry says, with the code of the chosen language.
std::string languageCaption();
// The entry on the screen and its .def, of which the rows of the list are made.
struct LanguageEntry {
    int x, y, w, h;
    const char* sprite;
    bool inMenu;    // else in the system options
};
// True if the player has chosen another language.
bool chooseLanguage(const LanguageEntry& entry);
// Only from the main menus, after translating the buttons behind the prompt.
void offerLanguageRestart();
}
#endif
