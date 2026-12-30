#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "townmgr.h"
#include "button.h"
#include "inputmgr.h"
#include "era_profile.h"
#include "window.h"
#include "resourcemanager.h"
#include "modpicture.h"
#include "winmgr.h"
#include "era.h"
#include "era_buttons.h"
#include "era_draft.h"
#include "era_window.h"
#include "era_rules.h"
#include "bridge.h"

#include <list>
#include <map>
#include <string.h>
#include <string>
#include <vector>

namespace Era {
namespace {
enum { FirstButton = 9100, MaximumControls = 16, MaximumTownRows = 32 };

// A live widget has a unique ID even while a child dialog is open. The
// textButton destructor releases precisely its own binding.
struct Added : ButtonOwner {
    Listener origin;
    widget* control;
    Screen screen;
    bool needsTownMenu;
    std::string hint;
    std::string help;
};

typedef std::map<int, Added> Bindings;
Bindings s_bindings;

const Added* binding(int id)
{
    if (id < FirstButton)
        return NULL;
    Bindings::const_iterator at = s_bindings.find(id);
    return at == s_bindings.end() ? NULL : &at->second;
}

struct Declaration {
    Listener owner;
    ScreenButton item;
    widget* covered;
};

typedef std::vector<Declaration> Controls;

widget* find(const std::vector<widget*>& widgets, int id)
{
    for (unsigned i = 0; i < widgets.size(); ++i)
        if (widgets[i] && widgets[i]->id == id)
            return widgets[i];
    return NULL;
}

bool spriteName(const char* name)
{
    const size_t size = strlen(name);
    return size > 4 && !stricmp(name + size - 4, ".def") &&
           strspn(name, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") == size - 4;
}

// What is wrong with a button, or NULL once it has its place.
const char* reserve(Screen screen, int width, int height, const ScreenButton& item, const Listener& owner,
                    Controls& accepted, const std::vector<widget*>* widgets)
{
    if (!item.name[0])
        return "a control needs a local name";
    for (unsigned i = 0; i < accepted.size(); ++i) {
        const ScreenButton& previous = accepted[i].item;
        if (!stricmp(previous.name, item.name))
            return "duplicate control name on this screen";
        if (item.covers && item.covers == previous.covers)
            return "native control already replaced";
    }
    if (item.beside && screen != TownScreen)
        return "only a town button can depend on the town menu";
    if (screen != TownMenuScreen && !subscribed(onClicked, owner.module) &&
        !(screen == HeroScreen && subscribed(onHeroCommand, owner.module)))
        return "control needs a command handler";
    widget* label = widgets && item.covers ? find(*widgets, item.covers) : NULL;
    if (screen == TownMenuScreen) {
        // The template uses 30 px for margins and 128 px for the caption.
        if (!*item.caption || item.key || item.x || item.y || item.width + 158 > width || item.height > height)
            return "invalid town menu row";
        if (!subscribed(onTownCommand, owner.module))
            return "town menu row needs a command handler";
    } else if (screen != OptionsScreen) {
        if (!item.width || !item.height || item.x + item.width > width || item.y + item.height > height)
            return "control outside the window";
        if (item.covers && !label)
            return "unavailable native control";
        if (!spriteName(item.sprite))
            return "invalid button sprite name";
    }
    Declaration one;
    one.owner = owner;
    one.item = item;
    one.covered = label;
    accepted.push_back(one);
    return NULL;
}

// A key with Alt held that stands for a button of a rule, even where the
// picture of the button is missing.
struct AltKey {
    Listener origin;
    Screen screen;
    int key;
    std::string button;
};
std::vector<AltKey> s_altKeys;

// The buttons and keys that the running listener of ScreenOpened adds.
struct Draft {
    Screen screen;
    std::list<ScreenButton> buttons;
    std::vector<AltKey> keys;
};
Draft* s_draft;
// Whom the hero screen shows.
const hero* s_hero;

// Each listener adds its buttons in one piece. A mistake drops all of them.
// `where` is the town of a town menu, `widgets` what the screen has so far.
void openScreen(Screen screen, int width, int height, const town* where, const std::vector<widget*>* widgets,
                Controls& accepted)
{
    for (unsigned k = s_altKeys.size(); k--;)
        if (s_altKeys[k].screen == screen)
            s_altKeys.erase(s_altKeys.begin() + k);
    if (!handles(onScreenOpened))
        return;
    ScreenOpened e = {0};
    ScreenOpenedResult r;
    e.screen = screen;
    e.width = width;
    e.height = height;
    e.player = unsigned(giCurPlayer) < kNumPlayers ? giCurPlayer : -1;
    e.hero = screen == HeroScreen && s_hero ? int(s_hero->id) : -1;
    if (!where && screen == TownScreen && gpTownManager)
        where = gpTownManager->currTown;
    e.town = where ? int(where->id) : -1;
    const unsigned most = screen == TownMenuScreen ? MaximumTownRows : MaximumControls;
    Listener who;
    for (bool more = firstListener(onScreenOpened, who); more; more = nextListener(who)) {
        const unsigned before = accepted.size();
        Draft draft;
        draft.screen = screen;
        s_draft = &draft;
        const bool done = emitOne(who, e, r);
        s_draft = NULL;
        const char* error = NULL;
        std::list<ScreenButton>::iterator it;
        for (it = draft.buttons.begin(); done && !error && it != draft.buttons.end(); ++it)
            error = accepted.size() >= most ? "too many controls on this screen"
                                            : reserve(screen, width, height, *it, who, accepted, widgets);
        if (error) {
            accepted.resize(before);
            rejectRequest(who, error);
        } else if (done)
            for (unsigned n = 0; n < draft.keys.size(); ++n) {
                s_altKeys.push_back(draft.keys[n]);
                s_altKeys.back().origin = who;
            }
    }
}
}

// Only existing confirmation controls may gain a second shortcut. Space
// already swaps the heroes of a town and advances the placement of troops.
bool spaceConfirms(int id, int hotkey, const char* image)
{
    if (!image || (id != DIALOG_RETURN_OK && id != DIALOG_RETURN_ACCEPT && hotkey != KEYCODE_ENTER) ||
        !stricmp(image, "tsbtns.def") || !stricmp(image, "icm012.def") || !stricmp(image, "icm012q.def"))
        return false;
    // The menus go by the rules that the next game will have.
    if (plugins())
        return setting(World::SettingSpaceConfirms) != 0;
    return !network() && (menuRevision() || prepareMenu()) && menuSetting(World::SettingSpaceConfirms) != 0;
}

bool backpackArrows() { return setting(World::SettingBackpackArrows) != 0; }

ScreenButton* draftButton(int number)
{
    if (!s_draft || number < 0)
        return NULL;
    std::list<ScreenButton>::iterator it = s_draft->buttons.begin();
    while (it != s_draft->buttons.end() && number--)
        ++it;
    return it == s_draft->buttons.end() ? NULL : &*it;
}

int draftScreen() { return s_draft ? int(s_draft->screen) : -1; }

int addDraft(const ScreenButton& one)
{
    s_draft->buttons.push_back(one);
    return s_draft->buttons.size() - 1;
}

void addDraftKey(const char* button, int key)
{
    AltKey one;
    one.screen = s_draft->screen;
    one.key = key;
    one.button = button;
    s_draft->keys.push_back(one);
}

void addButtons(Screen screen, std::vector<widget*>& widgets, int width, int height, const hero* who)
{
    s_hero = who;
    Controls accepted;
    openScreen(screen, width, height, NULL, &widgets, accepted);
    int id = FirstButton;
    for (unsigned i = 0; i < accepted.size(); ++i) {
        const Declaration& one = accepted[i];
        const ScreenButton& b = one.item;
        while (id < DIALOG_RETURN_OK && binding(id))
            ++id;
        if (id >= DIALOG_RETURN_OK) {
            rejectRequest(one.owner, "no free control ID");
            return;
        }
        Added& entry = s_bindings[id];
        entry.origin = one.owner;
        entry.name = b.name;
        entry.module = one.owner.module;
        entry.generation = one.owner.generation;
        entry.screen = screen;
        entry.needsTownMenu = b.beside;
        entry.hint = expandNames(b.hint);
        entry.help = expandNames(b.help);
        entry.control = new textButton(b.x, b.y, b.width, b.height, id, b.sprite, b.caption, "smalfont.fnt",
                                       button::eButtonNormal, button::eButtonSelected, false, b.key,
                                       widget::BUTTON, font::PRIMARY);
        entry.control->set_help_text(entry.hint.c_str(), entry.help.c_str(), true);
        widgets.push_back(entry.control);
        if (one.covered)
            one.covered->hide();
        ++id;
    }
}

void removeButton(const widget& item)
{
    const Added* entry = binding(item.id);
    if (entry && entry->control == &item)
        s_bindings.erase(item.id);
}

std::vector<OptionButton> optionButtons()
{
    std::vector<OptionButton> buttons;
    Controls accepted;
    openScreen(OptionsScreen, 0, 0, NULL, NULL, accepted);
    for (unsigned i = 0; i < accepted.size(); ++i) {
        const Declaration& one = accepted[i];
        OptionButton row;
        row.name = one.item.name;
        row.module = one.owner.module;
        row.generation = one.owner.generation;
        row.caption = expandNames(one.item.caption);
        row.help = expandNames(one.item.help);
        buttons.push_back(row);
    }
    return buttons;
}

TownOptions townOptions(const town& city)
{
    TownOptions rows;
    Controls accepted;
    openScreen(TownMenuScreen, 222, 288, &city, NULL, accepted);
    for (unsigned i = 0; i < accepted.size(); ++i) {
        const Declaration& one = accepted[i];
        TownOption row;
        row.name = one.item.name;
        row.module = one.owner.module;
        row.generation = one.owner.generation;
        row.caption = one.item.caption;
        row.sprite = one.item.sprite;
        row.width = one.item.width;
        row.height = one.item.height;
        row.hint = one.item.hint;
        row.help = one.item.help;
        rows.push_back(row);
    }
    return rows;
}

const char* altButton(Screen screen, int key)
{
    for (unsigned i = 0; key && i < s_altKeys.size(); ++i)
        if (s_altKeys[i].screen == screen && s_altKeys[i].key == key && activeListener(s_altKeys[i].origin))
            return s_altKeys[i].button.c_str();
    return NULL;
}

const char* addedButton(int id)
{
    const Added* one = binding(id);
    return one ? one->name.c_str() : NULL;
}

bool buttonOwner(Screen screen, int id, ButtonOwner& owner)
{
    const Added* one = binding(id);
    if (!one || one->screen != screen || !activeListener(one->origin))
        return false;
    const widget& item = *one->control;
    const int needed = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
    if ((item.status & needed) != needed ||
        (item.status & (widget::WIDGET_DISABLED | widget::WIDGET_DIMMED | widget::WIDGET_ASLEEP)))
        return false;
    if (gpWindowManager && gpWindowManager->lastActive && gpWindowManager->lastActive != item.parentWindow)
        return false;
    owner = *one;
    return true;
}

std::string addedHint(int id)
{
    const Added* one = binding(id);
    return one && activeListener(one->origin) ? one->hint : std::string();
}

// The town screen shows the help of a button in a window with OK, the others as a popup.
bool addedHelp(Screen screen, int id)
{
    const Added* one = binding(id);
    if (!one || one->screen != screen)
        return false;
    if (!one->help.empty()) {
        Box box;
        beginBox(box, screen == TownScreen ? BoxMessage : BoxPopup, one->help.c_str());
        showBox(box);
    }
    return true;
}

void showMenuButtons(heroWindow* window, bool shown)
{
    if (!window)
        return;
    for (Bindings::const_iterator it = s_bindings.begin(); it != s_bindings.end(); ++it) {
        const Added& one = it->second;
        if (!one.needsTownMenu || window->GetWidget(it->first) != one.control || !activeListener(one.origin))
            continue;
        const int drawn = widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN;
        if (shown)
            window->WidgetSetStatus(it->first, drawn);
        else
            window->WidgetClearStatus(it->first, drawn);
    }
}
}
