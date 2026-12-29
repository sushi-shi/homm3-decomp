#ifndef HOMM3_ERA_LANGUAGE_H
#define HOMM3_ERA_LANGUAGE_H
#include <string>
#include <vector>

// The texts of the mods, "Mods\*\Lang\*.json", and above them those of the chosen language,
// "Mods\*\Lang\ru\*.json". The scripts have the English ones compiled in (era/texts.py); the
// windows of the plugins read the files, as the original does.
namespace Era {
// The text at a place such as "help.ui.search". The elements of a list count from 0.
// A place that no file has comes back as it is, as in the original, and is written to the log.
const char* modText(const char* place);
const char* modText(const std::string& place);
// NULL for an optional key without an entry in either language.
const char* findModText(const std::string& place);
bool hasModText(const std::string& place);
enum DialogFont { SmallFont, MediumFont, BigFont, OptionsIntroFont };
const char* dialogFont(DialogFont face);
// WoG's native dialogs also read their own numbered text resource.
const char* dialogText(unsigned row, const char* fallback);
// Reread the Lang folders, retaining pointers already given to tables and windows.
void reloadPlaceTexts();
// A signed setting. On failure keep the supplied number unchanged.
bool parseModNumber(const char* text, int& number);
// Skip a staged mod whose rules are absent from this game.
int modNumber(const std::string& place, int otherwise, const char* skip = NULL);
// The names one step below a place: "help" has "creatures", "ui", "wog" and more.
std::vector<std::string> modNames(const std::string& place);
// The folders of the mods, in the order of their names.
std::vector<std::string> installedMods();
// Filenames only. Help can list a mod's plugins without opening any of them.
std::vector<std::string> pluginNames(const std::string& folder, const std::string& directory);

struct ModLanguage {
    std::string code;    // the name of its folders
    std::string name;    // in the letters of the language of now
    int page;            // the code page of its texts
    // Whether the code page of now has all letters of the name.
    bool legible() const { return name.find('?') == std::string::npos; }
};
// Those that have a name in the texts, in the order of their codes.
std::vector<ModLanguage> modLanguages();
// The code of the chosen one, "en" at first.
const std::string& modLanguage();
int modCodePage();
// Takes another one and keeps the choice. If that fails the old one stays. What modText has
// returned before remains valid.
bool setModLanguage(const ModLanguage& chosen);
// The text of the chosen language itself, NULL where it has none.
const char* translatedText(const std::string& place);

// Turns the tags of ERA in a text into the control characters that font.cpp draws:
//   {~Gold}...}  {~00AAFF}...}      a colour by its name or its number
//   {~text align=center}...}        where the lines stand
//   {~>name.def:0:5 valign=top}     a picture
std::string richText(const char* text);
std::string richText(const std::string& text);

// Puts values into a text of the mods in their order for %s, %d and %i. A translation
// with other marks than the original loses a value, not the game.
std::string fillText(const std::string& form, const std::string& a, const std::string& b = "", const std::string& c = "");
std::string fillText(const std::string& form, const std::string& a, const std::string& b,
                     const std::string& c, const std::string& d, const std::string& e);
std::string numberText(int value);

// Values that a window keeps for the next start, with the game's own settings.
int keptNumber(const char* name, int otherwise);
bool keepNumber(const char* name, int value);
std::string keptText(const char* name);
bool keepText(const char* name, const std::string& value);
}
#endif
