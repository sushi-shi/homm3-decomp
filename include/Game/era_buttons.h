#ifndef HOMM3_ERA_BUTTONS_H
#define HOMM3_ERA_BUTTONS_H
#include "era_input.h"
#include <string>
#include <vector>
class heroWindow;
class widget;

// A screen accepts declarations from the active profile before attaching
// its widgets. A control belongs to its declaring module until destruction.
namespace Era {
// GEM also accepts Space on the game's confirmation buttons.
bool spaceConfirms(int id, int hotkey, const char* image);
// To be called before a window takes its widgets from the list.
void addButtons(Screen screen, std::vector<widget*>& widgets, int width, int height,
                bool* backpackArrows = 0, const hero* who = 0);
void removeButton(const widget& item);
struct ScreenHint;
std::string screenHint(ScreenHint& event);
struct AdventureLook;
struct AdventureLookResult;
bool coherentLook(const AdventureLook& e, const AdventureLookResult& r);
// Prefixes belong to the adjusted trigger, suffixes to the restored cell.
void decorateMapHint(const AdventureLook& event, char* text, unsigned capacity);
// The button of a rule that a key presses while Alt is held, NULL for none.
const char* altButton(Screen screen, int key);
// The recorder uses the name even while an underlying window is asleep.
const char* addedButton(int widget);
std::string addedHint(int widget);
struct ButtonOwner {
    std::string module;
    std::string name;
    unsigned generation;
    ButtonOwner() : generation(0) {}
};
// An inactive control or another window cannot issue a command.
bool buttonOwner(Screen screen, int id, ButtonOwner& owner);
// Whether the front window received an optional button, even if disabled.
// A null name matches any control owned by the listener on this screen.
bool hasControl(Screen screen, const char* module, const char* name);
// Shows the text of the right click. False for other widgets.
bool addedHelp(Screen screen, int widget);
// Update the controls that require a nonempty town menu.
void showMenuButtons(heroWindow* window, bool shown);

// ERA_SystemOptionsExtension shows the buttons of the scripts (RegisterErmCallbackButton)
// in a list of its own, so theirs have no place and no picture.
struct OptionButton : ButtonOwner {
    std::string caption;
    std::string help;
};
std::vector<OptionButton> optionButtons();
bool activateOption(const OptionButton& option);

// The town menu lays out icon and text rows on a scrolling sheet.
struct TownContext;
struct TownOption : OptionButton {
    std::string sprite;
    std::string hint;
    int width, height;
    TownOption() : width(0), height(0) {}
};
typedef std::vector<TownOption> TownOptions;
TownOptions townOptions(const TownContext& city);
}
#endif
