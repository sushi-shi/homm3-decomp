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
    ScreenControl item;
    widget* covered;
    int key;      // of the keyboard, for the buttons of ScreenOpened
};

typedef std::vector<Declaration> Controls;

widget* heroLabel(const std::vector<widget*>& widgets, int replacement)
{
    int id;
    switch (replacement) {
    case ReplaceQuestLabel: id = THeroScreenWindow::QUEST_LABEL_ID; break;
    case ReplaceDismissLabel: id = THeroScreenWindow::DISMISS_LABEL_ID; break;
    default: return NULL;
    }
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

const char* reserve(const ScreenControls& screen, const ScreenControl& item, const Listener& owner,
                    Controls& accepted, const std::vector<widget*>* widgets)
{
    widget* label = widgets && item.replaces ? heroLabel(*widgets, item.replaces) : NULL;
    if (!item.name[0])
        return "a control needs a local name";
    for (unsigned i = 0; i < accepted.size(); ++i) {
        const ScreenControl& previous = accepted[i].item;
        if (!stricmp(previous.name, item.name))
            return "duplicate control name on this screen";
        if (item.key && item.key == previous.key)
            return "shortcut already bound on this screen";
        if (item.replaces && item.replaces == previous.replaces)
            return "native control already replaced";
    }
    if (item.needsTownMenu && screen.screen != TownScreen)
        return "only a town button can depend on the town menu";
    if (screen.screen != TownMenuScreen && !subscribed(onScreenCommand, owner.module) &&
        !subscribed(onClicked, owner.module) &&
        !(screen.screen == HeroScreen && subscribed(onHeroCommand, owner.module)))
        return "control needs a command handler";
    if (screen.screen == OptionsScreen) {
        if (!*item.caption || item.sprite[0] || item.width || item.height || item.x || item.y ||
            item.key || item.replaces || item.hint[0] || item.optional)
            return "an options row takes a caption and help only";
    } else if (screen.screen == TownMenuScreen) {
        // The template uses 30 px for margins and 128 px for the caption.
        // Its picture is resolved against the sheet when the row scrolls in.
        if (!*item.caption || !spriteName(item.sprite) || item.optional || item.key || item.replaces ||
            item.x || item.y || !item.width || !item.height ||
            item.width + 158 > screen.width || item.height > screen.height)
            return "invalid town menu row";
        if (!subscribed(onTownCommand, owner.module))
            return "town menu row needs a command handler";
    } else {
        if (!item.width || !item.height || item.x + item.width > screen.width || item.y + item.height > screen.height)
            return "control outside the window";
        if (item.replaces && !label)
            return "unavailable native control";
        if (!spriteName(item.sprite))
            return "invalid button sprite name";
        // Optional artwork can be absent on a loose installation. Leave
        // the native label visible and the shortcut free in that case.
        if (!ResourceManager::PointToSpriteResource(item.sprite))
            return item.optional ? NULL : "control needs an installed button sprite";
    }
    Declaration one;
    one.owner = owner;
    one.item = item;
    one.covered = item.replaces ? label : NULL;
    one.key = 0;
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
void openScreen(Screen screen, int width, int height, Controls& accepted)
{
    for (unsigned k = s_altKeys.size(); k--;)
        if (s_altKeys[k].screen == screen)
            s_altKeys.erase(s_altKeys.begin() + k);
    if (screen == TownMenuScreen || !handles(onScreenOpened))
        return;
    ScreenOpened e = {0};
    ScreenOpenedResult r;
    e.screen = screen;
    e.width = width;
    e.height = height;
    e.player = unsigned(giCurPlayer) < kNumPlayers ? giCurPlayer : -1;
    e.hero = screen == HeroScreen && s_hero ? int(s_hero->id) : -1;
    e.town = screen == TownScreen && gpTownManager && gpTownManager->currTown ? gpTownManager->currTown->id : -1;
    ScreenControls place = {0};
    place.screen = screen;
    place.width = width;
    place.height = height;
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
        for (it = draft.buttons.begin(); done && !error && it != draft.buttons.end(); ++it) {
            const unsigned size = accepted.size();
            error = accepted.size() >= MaximumControls ? "too many controls on this screen"
                                                       : reserve(place, it->item, who, accepted, NULL);
            if (accepted.size() > size)
                accepted.back().key = it->key;
        }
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

void declarations(Screen screen, int width, int height, const std::vector<widget*>* widgets, Controls& accepted,
                  const TownContext* city = NULL, bool* backpackArrows = NULL)
{
    openScreen(screen, width, height, accepted);
    Listener who;
    for (bool more = firstListener(onScreenControls, who); more; more = nextListener(who)) {
        const unsigned before = accepted.size();
        ScreenControls e = {0};
        e.screen = screen;
        e.player = giCurPlayer;
        e.width = width;
        e.height = height;
        if (city)
            e.city = *city;
        const int room = (city ? MaximumTownRows : MaximumControls) - int(before);
        e.room = room < MaximumControls ? room : MaximumControls;
        ScreenControlsResult r = {0};
        if (!emitOne(who, e, r))
            continue;
        const char* error = r.backpackArrows && (screen != HeroScreen || !subscribed(onScreenCommand, who.module)) ?
                            "backpack arrows need a hero screen command handler" :
                            r.count > e.room ? "too many controls on this screen" : NULL;
        for (int i = 0; !error && i < r.count; ++i)
            error = reserve(e, r.items[i], who, accepted, widgets);
        if (error) {
            // Validate the entire contribution before hiding native labels.
            accepted.resize(before);
            rejectRequest(who, error);
        } else if (r.backpackArrows && backpackArrows)
            *backpackArrows = true;
    }
}

int shortcut(int key)
{
    switch (key) {
    case ShortcutPageUp: return KEYCODE_PAGE_UP;
    case ShortcutPageDown: return KEYCODE_PAGE_DOWN;
    default: return 0;
    }
}

std::string hintText(const ButtonOwner& owner, Screen screen, int kind, const std::string& original)
{
    ScreenHint hint = {0};
    hint.kind = kind;
    hint.screen = screen;
    hint.player = giCurPlayer;
    strcpy(hint.module, owner.module.c_str());
    strcpy(hint.button, owner.name.c_str());
    strncpy(hint.original, original.c_str(), kind == HintStatus ? 199 : sizeof(hint.original) - 1);
    return screenHint(hint);
}
}

std::string screenHint(ScreenHint& event)
{
    std::string base = event.original;
    std::string suffix;
    bool replaced = false;
    const unsigned limit = event.kind == HintStatus ? 200 : sizeof(event.original);
    Listener who;
    for (bool more = firstListener(onScreenHint, who); more; more = nextListener(who)) {
        ScreenHintResult reply = {{0}};
        if (!emitOne(who, event, reply))
            continue;
        const bool replace = !replaced && reply.message[0];
        const unsigned length = replace ? strlen(reply.message) : base.size();
        if (length + suffix.size() + strlen(reply.suffix) >= limit) {
            rejectRequest(who, "screen hint too long for the control");
            continue;
        }
        if (replace) {
            base = reply.message;
            replaced = true;
        }
        suffix += reply.suffix;
    }
    return base + suffix;
}

bool coherentLook(const AdventureLook& e, const AdventureLookResult& r)
{
    if (e.phase == LookInspect)
        return !r.show && !r.text[0] && !r.prefix[0] && !r.suffix[0];
    if (r.action || r.seen || r.prompt[0] || r.movement || r.radius)
        return false;
    for (int i = 0; i < 2; ++i)
        if (r.pictures[i].kind || r.pictures[i].id)
            return false;
    switch (e.phase) {
    case LookHover: return !r.show && !r.prefix[0] && !r.suffix[0];
    case LookPopup: return !r.prefix[0] && !r.suffix[0] && (!r.show || !r.text[0]);
    case LookPrefix: return !r.show && !r.text[0] && !r.suffix[0];
    case LookSuffix: return !r.show && !r.text[0] && !r.prefix[0];
    default: return false;
    }
}

void decorateMapHint(const AdventureLook& event, char* text, unsigned capacity)
{
    const bool prefix = event.phase == LookPrefix;
    if (!prefix && event.phase != LookSuffix)
        return;
    const unsigned size = strlen(text);
    std::string added;
    Listener who;
    for (bool more = firstListener(onAdventureLook, who); more; more = nextListener(who)) {
        AdventureLookResult r = {{0}};
        if (!emitOne(who, event, r))
            continue;
        const char* part = prefix ? r.prefix : r.suffix;
        if (!coherentLook(event, r)) {
            rejectRequest(who, "inconsistent map hint");
            continue;
        }
        if (!*part)
            continue;
        if (size + added.size() + strlen(part) >= capacity) {
            rejectRequest(who, "map hint too long for the status line");
            continue;
        }
        added += part;
    }
    if (added.empty())
        return;
    if (prefix)
        memmove(text + added.size(), text, size + 1);
    memcpy(text + (prefix ? 0 : size), added.c_str(), added.size() + (prefix ? 0 : 1));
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

void addButtons(Screen screen, std::vector<widget*>& widgets, int width, int height, bool* backpackArrows, const hero* who)
{
    s_hero = who;
    if (backpackArrows)
        *backpackArrows = false;
    if (!handles(onScreenControls) && !handles(onScreenOpened))
        return;
    Controls accepted;
    declarations(screen, width, height, screen == HeroScreen ? &widgets : NULL, accepted, NULL, backpackArrows);
    int id = FirstButton;
    for (unsigned i = 0; i < accepted.size(); ++i) {
        const Declaration& one = accepted[i];
        const ScreenControl& b = one.item;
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
        entry.needsTownMenu = b.needsTownMenu;
        entry.hint = expandNames(b.hint);
        entry.help = expandNames(b.help);
        entry.control = new textButton(b.x, b.y, b.width, b.height, id, b.sprite, b.caption, "smalfont.fnt",
                                       button::eButtonNormal, button::eButtonSelected, false,
                                       one.key ? one.key : shortcut(b.key),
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
    declarations(OptionsScreen, 0, 0, NULL, accepted);
    for (unsigned i = 0; i < accepted.size(); ++i) {
        const Declaration& one = accepted[i];
        OptionButton row;
        row.name = one.item.name;
        row.module = one.owner.module;
        row.generation = one.owner.generation;
        row.caption = expandNames(one.item.caption);
        row.help = hintText(row, OptionsScreen, HintHelp, expandNames(one.item.help));
        buttons.push_back(row);
    }
    return buttons;
}

TownOptions townOptions(const TownContext& city)
{
    TownOptions rows;
    Controls accepted;
    declarations(TownMenuScreen, 222, 288, NULL, accepted, &city);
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

bool hasControl(Screen screen, const char* module, const char* name)
{
    for (Bindings::const_iterator i = s_bindings.begin(); i != s_bindings.end(); ++i) {
        const Added& item = i->second;
        if (item.screen == screen && item.module == module && (!name || item.name == name) &&
            activeListener(item.origin) && gpWindowManager && item.control->parentWindow == gpWindowManager->lastActive)
            return true;
    }
    return false;
}

std::string addedHint(int id)
{
    const Added* one = binding(id);
    return one && activeListener(one->origin) ? hintText(*one, one->screen, HintStatus, one->hint) : "";
}

// The town screen shows the help of a button in a window with OK, the others as a popup.
bool addedHelp(Screen screen, int id)
{
    const Added* one = binding(id);
    if (!one || one->screen != screen)
        return false;
    const std::string text = hintText(*one, screen, HintHelp, one->help);
    if (!text.empty()) {
        Box box;
        beginBox(box, screen == TownScreen ? BoxMessage : BoxPopup, text.c_str());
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
