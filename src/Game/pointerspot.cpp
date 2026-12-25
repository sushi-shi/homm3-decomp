// What the pointer of a game pad's stick is over (Platform/Pointer.h).
#include "pointerspot.h"

#include "kbwin.h"
#include "Platform/Pointer.h"
#include "Platform/ScreenKeyboard.h"

#include "adventuremapwindow.h"
#include "adventureoptionswindow.h"
#include "advmgr.h"
#include "army.h"
#include "border.h"
#include "button.h"
#include "campaign.h"
#include "campaignbrief.h"
#include "campaignwindow.h"
#include "cmbtmgr.h"
#include "combatoptionswindow.h"
#include "combatresultswindow.h"
#include "combatwindow.h"
#include "customcampaignwindow.h"
#include "dialogbox.h"
#include "drawing.h"
#include "game.h"
#include "gametypewindow.h"
#include "hero.h"
#include "hiscore.h"
#include "iconwdgt.h"
#include "kb.h"
#include "language.h"
#include "levelupwindow.h"
#include "mainmenu.h"
#include "mousemgr.h"
#include "overview.h"
#include "prefs.h"
#include "resourcedisplay.h"
#include "recruit.h"
#include "sacrifice_window.h"
#include "singleselectionwindow.h"
#include "slider.h"
#include "soundmgr.h"
#include "spellbookwindow.h"
#include "strip.h"
#include "swapmgr.h"
#include "systemoptionswindow.h"
#include "textntry.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "towngatewindow.h"
#include "townmgr.h"
#include "tradpost.h"
#include "viewwrld.h"
#include "window.h"
#include "winmgr.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <typeinfo>
#include <vector>

// Defined in kb.cpp.
TDialogBox* GetCurrentNormalDialog();
extern i32 giNormalDialogMBType;

namespace {

using platform::PointerSpot;

// Larger ones are easy to hit, and most are backgrounds. Buttons all count.
const i32 kSmall = 200;

// Numbers for what is no object of its own. A pointer is even.
std::uintptr_t placeNumber(i32 kind, i32 a, i32 b)
{
    // The squares left of the game's screen count below zero.
    const i32 row = 0x1000;
    return static_cast<std::uintptr_t>((kind * row + a + row / 2) * row + b) * 2 + 1;
}
enum { kMapSquare = 1, kCombatHex = 2, kTownBuilding = 3 };

// On the adventure map the pointer's picture tells what a click does. Six
// pictures repeat for each further day of the way; walking and sailing
// have a target in every square and are left out.
//
//     0 arrow  1 wait  2 hero  3 town | 4 walk 5 sword 6 sail
//     7 anchor 8 exchange 9 visit     | 10 .. 27 the same, later days
//     28 .. 31 visit by boat
bool adventureAction(i32 frame)
{
    if (frame >= ADV_WALK_POINTER && frame < ADV_BOAT_EVENT_POINTER) {
        frame = ADV_WALK_POINTER + (frame - ADV_WALK_POINTER) % ADV_MULTI_TURN_OFFSET;
        return frame != ADV_WALK_POINTER && frame != ADV_BOAT_POINTER;
    }
    return frame == ADV_HERO_INFO_POINTER || frame == ADV_TOWN_INFO_POINTER
        || (frame >= ADV_BOAT_EVENT_POINTER && frame < ADV_SCROLL_POINTER);
}

bool combatAction(i32 frame)
{
    switch (frame) {
    case SELECT_NULL:
    case SELECT_MOVE:
    case SELECT_FLY:
    case SELECT_ARMY_INFO:
    case CBT_ARROW_POINTER:
    case SELECT_TELEPORT:
        return false;
    }
    return true;
}

// The target on the battlefield, 0 for none: every enemy, in reach or not,
// and otherwise what the pointer's picture shows.
std::uintptr_t combatTarget(i32 x, i32 y)
{
    if (!combatManager::InCombatArea(x, y))
        return 0;
    const i32 hex = gpCombatManager->GetGridIndex(x, y);
    // A wide creature stands on two hexes and is one target.
    const army* stack = NULL;
    if (hex >= 0 && hex < COMBAT_GRID_CELLS && gpCombatManager->cell[hex].HasArmy())
        stack = gpCombatManager->cell[hex].get_army();
    const mouseManager::EPointerSet set = gpMouseManager->GetSet();
    const bool acts = set == mouseManager::SPELL_SET
        || (set == mouseManager::COMBAT_SET && combatAction(gpMouseManager->GetFrame()));
    if (stack && (acts || stack->get_owning_side() != gpCombatManager->currArmyGroup))
        return reinterpret_cast<std::uintptr_t>(stack);
    return acts ? placeNumber(kCombatHex, 0, hex + 1) : 0;
}

// The target on the adventure map, 0 for none.
std::uintptr_t mapTarget(i32 x, i32 y)
{
    if (gpAdvManager->InMapArea(x, y)
        && gpMouseManager->GetSet() == mouseManager::ADVENTURE_SET
        && adventureAction(gpMouseManager->GetFrame()))
        return placeNumber(kMapSquare, gpAdvManager->lastHoverX, gpAdvManager->lastHoverY);
    return 0;
}

// Texts, frames and pictures without a number only decorate.
bool takesClicks(const widget* found)
{
    if (dynamic_cast<const button*>(found) || dynamic_cast<const slider*>(found)
        || dynamic_cast<const textEntryWidget*>(found))
        return true;
    if (found->id == NO_WIDGET_ID || dynamic_cast<const type_text_scroller*>(found))
        return false;
    if (dynamic_cast<const textWidget*>(found) || dynamic_cast<const border*>(found))
        return found->get_help_text() || found->get_rclick_text();
    return true;
}

// In a message box: its buttons, a long text's slider and, where the
// player is to choose, the pictures.
bool answersMessage(const widget* found)
{
    if (dynamic_cast<const type_normal_dialog_frame*>(found))
        return giNormalDialogMBType == NORMAL_DIALOG_CHOOSE
            || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL;
    return dynamic_cast<const button*>(found) || dynamic_cast<const slider*>(found)
        || dynamic_cast<const type_text_scroller*>(found);
}

// The widget that gets a click, in the order of BroadcastMessage. Unlike
// findWidgetPtr this sees those of a TSubWindow and a town's buildings,
// which are no members of the window's vector.
const widget* clickedWidget(const heroWindow& window, i32 x, i32 y)
{
    x -= window.x;
    y -= window.y;
    const i32 off = widget::WIDGET_DISABLED | widget::WIDGET_DIMMED | widget::WIDGET_DIMMED_NODRAW;
    for (const widget* at = window.tailWidget; at; at = at->prevWidget) {
        if ((at->status & widget::WIDGET_ACTIVE) && !(at->status & off) && !at->is_asleep()
            && x >= at->x && y >= at->y && x < at->x + at->width && y < at->y + at->height)
            return at;
    }
    return NULL;
}

bool usable(const widget* found)
{
    const i32 off = widget::WIDGET_DISABLED | widget::WIDGET_DIMMED | widget::WIDGET_DIMMED_NODRAW;
    return found && (found->status & widget::WIDGET_ACTIVE) && !(found->status & off)
        && !found->is_asleep();
}

// Things side by side of which the player chooses one.
struct Choice {
    std::vector<const widget*> items;
    // The place of the chosen one in items, -1 for none.
    i32 chosen = -1;
};

// Some windows draw a frame around what is chosen, and hide the others.
void addFramed(Choice& choice, const widget* item, const widget* frame)
{
    if (!usable(item) || !frame)
        return;
    if (frame->status & widget::WIDGET_DRAWN)
        choice.chosen = static_cast<i32>(choice.items.size());
    choice.items.push_back(item);
}

// Choices that the window's OK only has to confirm.
Choice freeChoice(heroWindow& window)
{
    Choice choice;
    if (&window == GetCurrentNormalDialog()) {
        if (giNormalDialogMBType == NORMAL_DIALOG_CHOOSE
            || giNormalDialogMBType == NORMAL_DIALOG_CHOOSE_OPTIONAL) {
            for (i32 id : { DIALOG_RETURN_CHOICE_1, DIALOG_RETURN_CHOICE_2 })
                addFramed(choice, window.GetWidget(id), window.GetWidget(id));
        }
    } else if (dynamic_cast<TLevelUpWindow*>(&window)) {
        addFramed(choice, window.GetWidget(TLevelUpWindow::SKILLICON_1_ID),
                  window.GetWidget(TLevelUpWindow::SKILLBORDER_1_ID));
        addFramed(choice, window.GetWidget(TLevelUpWindow::SKILLICON_2_ID),
                  window.GetWidget(TLevelUpWindow::SKILLBORDER_2_ID));
    } else if (dynamic_cast<TCampaignBrief*>(&window)) {
        for (i32 id = TCampaignBrief::FIRST_BONUS_BORDER_ID;
             id <= TCampaignBrief::LAST_BONUS_BORDER_ID; ++id)
            addFramed(choice, window.GetWidget(id), window.GetWidget(id));
    }
    return choice;
}

// Choices whose OK spends gold. One is chosen from the start, so a click on
// it must not say OK.
Choice costlyChoice(heroWindow& window)
{
    Choice choice;
    if (dynamic_cast<TTavernWindow*>(&window)) {
        for (i32 i = 0; i < 2; ++i) {
            if (gpGame->GetLocalPlayer()->recruits[i] != eHeroNone)
                addFramed(choice, window.GetWidget(TTavernWindow::RECRUIT_0_ID + i),
                          window.GetWidget(TTavernWindow::RECRUIT_0_FRAME_ID + i));
        }
    } else if (const TRecruitWindow* recruit = dynamic_cast<TRecruitWindow*>(&window)) {
        for (i32 i = 0; i < RECRUIT_SLOT_COUNT; ++i) {
            const widget* creature = window.GetWidget(RECRUIT_CREATURE_0_ID + i);
            if (!usable(creature))
                continue;
            if (i == recruit->m_recruitInfo->selectedPosition)
                choice.chosen = static_cast<i32>(choice.items.size());
            choice.items.push_back(creature);
        }
    }
    // From left to right: four creatures stand in another order than their
    // numbers.
    const widget* chosen = choice.chosen < 0 ? NULL : choice.items[choice.chosen];
    std::sort(choice.items.begin(), choice.items.end(),
              [](const widget* a, const widget* b) { return a->x < b->x; });
    for (std::size_t i = 0; i < choice.items.size(); ++i) {
        if (choice.items[i] == chosen)
            choice.chosen = static_cast<i32>(i);
    }
    return choice;
}

bool contains(const widget* found, i32 x, i32 y)
{
    return x >= found->x && y >= found->y && x < found->x + found->width
        && y < found->y + found->height;
}

// The windows whose buttons are the lines of a menu.
bool isMenu(const heroWindow& window)
{
    return dynamic_cast<const TMainMenu*>(&window) || dynamic_cast<const TGameTypeWindow*>(&window)
        || dynamic_cast<const t_campaign_type_window*>(&window)
        || dynamic_cast<const TAdventureOptionsWindow*>(&window);
}

// A list that takes the arrow keys. The chosen line may be out of sight.
//
//     line   0 .. first-1     above
//            first            items[0]
//            ...              items[i]
//            .. lines-1       below
struct Rows {
    std::vector<const widget*> items;
    i32 first = 0;
    i32 lines = 0;
    i32 chosen = -1;

    bool has(const widget* item) const
    {
        return std::find(items.begin(), items.end(), item) != items.end();
    }
    const widget* chosenItem() const
    {
        const i32 place = chosen - first;
        return chosen >= 0 && place >= 0 && place < static_cast<i32>(items.size()) ? items[place] : NULL;
    }
};

Rows rowsOf(heroWindow& window)
{
    Rows rows;
    const TSingleSelectionWindow* files = dynamic_cast<TSingleSelectionWindow*>(&window);
    if (!files || !files->inScenarioOptions)
        return rows;
    rows.first = files->currentIndex;
    rows.lines = static_cast<i32>(files->shownCount());
    rows.chosen = files->currentMap;
    for (i32 id = TSingleSelectionWindow::SCENARIO_NAME_1_ID;
         id <= TSingleSelectionWindow::SCENARIO_NAME_18_ID; ++id) {
        const widget* row = window.GetWidget(id);
        if (usable(row) && rows.first + static_cast<i32>(rows.items.size()) < rows.lines)
            rows.items.push_back(row);
    }
    return rows;
}

bool isLevelSlider(const widget* found)
{
    return dynamic_cast<const slider*>(found) && found->width > found->height;
}

// The slider beside which a number needs no focus of its own.
const widget* levelSliderOf(const heroWindow& window)
{
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        if (usable(at) && (at->status & widget::WIDGET_DRAWN) && isLevelSlider(at))
            return at;
    }
    return NULL;
}

// The volumes of the options: ten pictures side by side, of which the game
// draws the one that is set. All of them take clicks.
//
//     item    0  1  2  3  4 [5] 6  7  8  9
std::vector<Choice> volumesOf(heroWindow& window)
{
    std::vector<i32> starts;
    if (dynamic_cast<TSystemOptionsWindow*>(&window))
        starts = { TSystemOptionsWindow::MUSIC_VOLUME_0_ID, TSystemOptionsWindow::EFFECTS_VOLUME_0_ID };
    else if (dynamic_cast<TCombatOptionsWindow*>(&window))
        starts = { TCombatOptionsWindow::MUSIC_VOLUME_0_ID, TCombatOptionsWindow::EFFECTS_VOLUME_0_ID };
    std::vector<Choice> volumes;
    for (i32 start : starts) {
        Choice volume;
        for (i32 id = start; id < start + VOLUME_STEPS; ++id)
            addFramed(volume, window.GetWidget(id), window.GetWidget(id));
        if (volume.chosen >= 0)
            volumes.push_back(volume);
    }
    return volumes;
}

struct Box {
    i32 x, y, width, height;
};

bool isTown(const heroWindow& window)
{
    return gpTownManager && &window == gpTownManager->townWindow;
}

bool isBuilding(const heroWindow& window, const widget* found)
{
    return isTown(window) && found && found->id >= 0 && found->id <= DWELLING_6_UPG_ID;
}

// The building at a place of the town's picture, -1 for none.
i32 buildingAt(i32 x, i32 y)
{
    if (x < 0 || x >= SCREEN_WIDTH || y < 0 || y >= SCREEN_HEIGHT)
        return -1;
    return gpTownManager->townWindow->zBuffer[y * SCREEN_WIDTH + x] - 1;
}

// What is to be seen of a building, which others partly hide:
//
//     +---------+
//     | ##      |   box     around the #
//     | ####..  |   x, y    the # next to their middle
//     | ######. |
//     +---------+
struct Building {
    const widget* item = NULL;
    Box box = { 0, 0, 0, 0 };
    i32 x = 0;
    i32 y = 0;
};

std::vector<Building> buildingsOf(heroWindow& window)
{
    std::vector<Building> buildings;
    if (!isTown(window))
        return buildings;
    struct Seen {
        i32 left = SCREEN_WIDTH, top = SCREEN_HEIGHT, right = -1, bottom = -1;
        i32 x = 0, y = 0;  // sums, below 480000 * 800
        i32 count = 0;
        i32 least = 0, bestX = -1, bestY = -1;
    };
    std::vector<Seen> seen(DWELLING_6_UPG_ID + 1);
    const auto each = [](const auto& act) {
        for (i32 y = 0; y < SCREEN_HEIGHT; ++y) {
            for (i32 x = 0; x < SCREEN_WIDTH; ++x) {
                const i32 id = buildingAt(x, y);
                if (id >= 0 && id <= DWELLING_6_UPG_ID)
                    act(id, x, y);
            }
        }
    };
    each([&](i32 id, i32 x, i32 y) {
        Seen& s = seen[id];
        s.left = std::min(s.left, x);
        s.right = std::max(s.right, x);
        s.top = std::min(s.top, y);
        s.bottom = std::max(s.bottom, y);
        s.x += x;
        s.y += y;
        ++s.count;
    });
    each([&](i32 id, i32 x, i32 y) {
        Seen& s = seen[id];
        const i32 wayX = x - s.x / s.count;
        const i32 wayY = y - s.y / s.count;
        // Not on the edge, where the next pixel is something else.
        const bool inside = buildingAt(x - 2, y) == id && buildingAt(x + 2, y) == id
            && buildingAt(x, y - 2) == id && buildingAt(x, y + 2) == id;
        const i32 way = wayX * wayX + wayY * wayY + (inside ? 0 : SCREEN_WIDTH * SCREEN_WIDTH);
        if (s.bestX < 0 || way < s.least) {
            s.least = way;
            s.bestX = x;
            s.bestY = y;
        }
    });
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        if (!isBuilding(window, at) || !usable(at) || seen[at->id].count == 0)
            continue;
        Seen& s = seen[at->id];
        buildings.push_back({ at, { s.left, s.top, s.right - s.left + 1, s.bottom - s.top + 1 },
                              s.bestX, s.bestY });
        s.count = 0;
    }
    return buildings;
}

// Things that are not simply the size of their widget.
struct Shapes {
    std::vector<Choice> volumes;
    std::vector<Building> buildings;
};

// Where a thing lies for the cross. A volume is one thing, whatever it is set
// to. A building counts by its middle, as they hide each other.
Box boxOf(const Shapes& shapes, const widget* item)
{
    const i32 half = 12;
    for (const Building& building : shapes.buildings) {
        if (building.item == item)
            return { building.x - half, building.y - half, 2 * half, 2 * half };
    }
    for (const Choice& volume : shapes.volumes) {
        if (std::find(volume.items.begin(), volume.items.end(), item) != volume.items.end()) {
            const widget* first = volume.items.front();
            const widget* last = volume.items.back();
            return { first->x, first->y, last->x + last->width - first->x, first->height };
        }
    }
    return { item->x, item->y, item->width, item->height };
}

// The pieces of a dialog box's edge.
bool isEdge(const heroWindow& window, const widget* found)
{
    const TDialogBox* box = dynamic_cast<const TDialogBox*>(&window);
    return box && found->id >= box->beginID && found->id <= box->endID;
}

// The campaigns' pictures are plain pictures without a help text.
bool isCampaign(const heroWindow& window, const widget* found)
{
    return dynamic_cast<const TCampaignWindow*>(&window) && found->id >= TCampaignWindow::CAMPAIGN1_ID
        && found->id <= TCampaignWindow::CAMPAIGN_SOD_SECRET_ID;
}

// The pointer has an artifact, which any slot may get.
bool carriesArtifact()
{
    return gpMouseManager->GetSet() == mouseManager::ARTIFACT_SET;
}

// The frame of a chosen creature lies over its picture, seen or not.
bool coversPicture(const heroWindow& window, const widget* found)
{
    for (const widget* at = window.headWidget; at && at != found; at = at->nextWidget) {
        if ((at->status & widget::WIDGET_DRAWN) && dynamic_cast<const iconWidget*>(at)
            && at->x == found->x && at->y == found->y)
            return true;
    }
    return false;
}

// Places that take clicks though nothing about their widget says so: pictures
// without a help text, large panels, lines of text, and slots that are not
// drawn while they are empty or not chosen.
bool isPlace(const heroWindow& window, const widget* found)
{
    const auto within = [found](i32 first, i32 last) { return found->id >= first && found->id <= last; };

    if (dynamic_cast<const TTradeResourceWindow*>(&window) || dynamic_cast<const TGiveResourceWindow*>(&window)
        || dynamic_cast<const TBuyArtifactWindow*>(&window) || dynamic_cast<const TSellArtifactWindow*>(&window)
        || dynamic_cast<const TSellCreatureWindow*>(&window))
        return within(MARKET_SELL_WOOD_ID, MARKET_SELL_GOLD_ID) || within(MARKET_BUY_WOOD_ID, MARKET_BUY_GOLD_ID)
            || within(GIVE_RECIPIENT_SLOT_0_ID, GIVE_RECIPIENT_SLOT_6_ID)
            || within(MARKET_ARTIFACT_SLOT_00_ID, MARKET_ARTIFACT_SLOT_22_ID)
            || within(MARKET_CREATURE_SLOT_0_ID, MARKET_CREATURE_SLOT_6_ID);
    // The eighth dwelling, of a Portal of Summoning, takes no clicks.
    if (dynamic_cast<const TCastleWindow*>(&window))
        return within(TCastleWindow::ROW_FRAME_ID,
                      TCastleWindow::ROW_FRAME_ID + TCastleWindow::ROW_SUMMONING_OFFSET - 1);
    if (dynamic_cast<const type_garrison_base_window*>(&window))
        return within(STRIP_TOP_SELECTOR_ID, STRIP_TOP_SELECTOR_ID + 6)
            || within(STRIP_BOTTOM_SELECTOR_ID, STRIP_BOTTOM_SELECTOR_ID + 6)
            || found->id == STRIP_BOTTOM_PORTRAIT_ID || found->id == STRIP_BOTTOM_OWNER_SELECTOR_ID;
    if (dynamic_cast<const THeroScreenWindow*>(&window))
        // Other heroes are not on show then (SetupHeroView).
        return within(THeroScreenWindow::ARMY_SLOT_0_ID, THeroScreenWindow::ARMY_SLOT_6_ID)
            || (!castleOpen
                && within(THeroScreenWindow::HERO_LOCATOR_0_ID, THeroScreenWindow::HERO_LOCATOR_7_ID))
            || (carriesArtifact()
                && within(THeroScreenWindow::BACKPACK_SLOT_0_ID, THeroScreenWindow::BACKPACK_SLOT_4_ID));
    if (dynamic_cast<const TSwapWindow*>(&window))
        return within(kSwapRolloverLeftArmy0, kSwapRolloverRightArmy6)
            || (carriesArtifact()
                && (within(kSwapRolloverLeftBackpack0, kSwapRolloverLeftBackpack4)
                    || within(kSwapRolloverRightBackpack0, kSwapRolloverRightBackpack4)));
    // The slots of these two are of classes of their own.
    const bool slot = dynamic_cast<const iconWidget*>(found) && typeid(*found) != typeid(iconWidget);
    if (dynamic_cast<const type_skeleton_window*>(&window))
        return slot;
    if (dynamic_cast<const type_sacrifice_window*>(&window))
        return slot && (carriesArtifact() || coversPicture(window, found));
    if (dynamic_cast<const TTownGateWindow*>(&window))
        return within(TTownGateWindow::TOWN_0_ID, TTownGateWindow::TOWN_8_ID);
    // The count beside a name takes clicks too.
    if (dynamic_cast<const t_custom_campaign_window*>(&window))
        return within(t_custom_campaign_window::FIRST_NAME_ID,
                      t_custom_campaign_window::FIRST_NAME_ID + t_custom_campaign_window::CAMPAIGN_LIST_ROWS - 1);
    return false;
}

// One rule for the things of every window; lists and choices add theirs.
bool takesFocus(const heroWindow& window, const widget* found)
{
    if (!usable(found) || found->id == NO_WIDGET_ID || isEdge(window, found))
        return false;
    if (isPlace(window, found)) {
        const widget* clicked = clickedWidget(window, window.x + found->x + found->width / 2,
                                              window.y + found->y + found->height / 2);
        // The border around the hero on show lies over that portrait.
        return clicked == found
            || (clicked && clicked->id == THeroScreenWindow::ACTIVE_HERO_BORDER_ID
                && dynamic_cast<const THeroScreenWindow*>(&window));
    }
    // A bare border is a place to click on a picture and is never drawn.
    const bool place = typeid(*found) == typeid(border);
    if (!place && !(found->status & widget::WIDGET_DRAWN))
        return false;
    if (dynamic_cast<const slider*>(found))
        return isLevelSlider(found);
    if (dynamic_cast<const textEntryWidget*>(found)) {
        if (levelSliderOf(window))
            return false;
    } else if (!dynamic_cast<const button*>(found) && !isCampaign(window, found)) {
        // The coins of a price; the creatures are a choice. The creatures
        // beside the high scores.
        if (dynamic_cast<const TRecruitWindow*>(&window) || dynamic_cast<const THighScoreWindow*>(&window))
            return false;
        if (dynamic_cast<const textWidget*>(found) || found->width > kSmall || found->height > kSmall
            || (!place && !takesClicks(found)))
            return false;
    }
    // Under something else it gets no click.
    return clickedWidget(window, window.x + found->x + found->width / 2,
                         window.y + found->y + found->height / 2) == found;
}

// A town's places for heroes and creatures: a click goes to a frame over the
// picture, which is only drawn when the place is chosen.
bool isTownPlace(const heroWindow& window, const widget* found)
{
    typedef TTownScreenWindow Town;
    return isTown(window)
        && ((found->id >= Town::TOWN_GARRISON_0_SELECTOR_ID && found->id <= Town::TOWN_GARRISON_6_SELECTOR_ID)
            || (found->id >= Town::HERO_ARMY_0_SELECTOR_ID && found->id <= Town::HERO_ARMY_6_SELECTOR_ID)
            || found->id == Town::GARRISON_PORTRAIT_SELECTOR_ID
            || found->id == Town::VISITING_PORTRAIT_SELECTOR_ID);
}

// The icons of what the player owns below a town: a click does nothing.
bool isResource(const heroWindow& window, const widget* found)
{
    return isTown(window) && found->id >= TResourceDisplay::WOOD_ICON_ID
        && found->id <= TResourceDisplay::GOLD_ICON_ID;
}

std::vector<const widget*> focusItems(heroWindow& window, const Rows& rows, const Shapes& shapes)
{
    const bool isMessage = &window == GetCurrentNormalDialog();
    std::vector<const widget*> items = rows.items;
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        if (isBuilding(window, at) || isResource(window, at))
            continue;
        if (isTownPlace(window, at) ? usable(at)
                                    : takesFocus(window, at) && (!isMessage || dynamic_cast<const button*>(at)))
            items.push_back(at);
    }
    for (const Building& building : shapes.buildings)
        items.push_back(building.item);
    for (const Choice& choice : { freeChoice(window), costlyChoice(window) }) {
        for (const widget* item : choice.items) {
            if (std::find(items.begin(), items.end(), item) == items.end())
                items.push_back(item);
        }
    }
    return items;
}

// The map and the battlefield keep the pointer and the arrow keys.
heroWindow* focusWindow()
{
    heroWindow* top = gpWindowManager ? gpWindowManager->GetTopWindow() : NULL;
    if (!top || NoFocus::any() || (gpAdvManager && top == gpAdvManager->advWindow)
        || (gpCombatManager && top == gpCombatManager->mainWindow)
        || dynamic_cast<TViewWorldWindow*>(top))
        return NULL;
    return top;
}

struct PointerPlace {
    i32 x, y;
    bool operator==(const PointerPlace& other) const { return x == other.x && y == other.y; }
};

// Every open window keeps its focus while another is on top of it.
struct Focus {
    const heroWindow* window;
    const widget* item;
    bool hadRows;
    Box box;  // of the item, from the window's corner
    // Where the pointer was when the rows were scrolled. As long as it is
    // there, the cross goes on from the chosen row.
    std::optional<PointerPlace> scrolledAt;
};
std::vector<Focus> g_focuses;

Focus& focusOf(const heroWindow& window)
{
    for (Focus& focus : g_focuses) {
        if (focus.window == &window)
            return focus;
    }
    g_focuses.push_back({ &window, NULL, false, { 0, 0, 0, 0 }, std::nullopt });
    return g_focuses.back();
}

// The focused thing, or NULL when it is gone or has no use now.
const widget* focused(heroWindow& window)
{
    const widget* item = focusOf(window).item;
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        if (at == item)
            return usable(at) ? at : NULL;
    }
    return NULL;
}

platform::FocusStep focusOn(heroWindow& window, const widget* item, bool click)
{
    platform::FocusStep step;
    step.taken = true;
    step.click = click;
    step.x = window.x + item->x + item->width / 2;
    step.y = window.y + item->y + item->height / 2;
    Focus& focus = focusOf(window);
    focus.item = item;
    focus.box = boxOf({ volumesOf(window), {} }, item);
    if (isBuilding(window, item)) {
        for (const Building& building : buildingsOf(window)) {
            if (building.item != item)
                continue;
            focus.box = building.box;
            step.x = building.x;
            step.y = building.y;
        }
    }
    return step;
}

// The mouse is still on the focused thing.
bool holdsMouse(const heroWindow& window, const widget* item, i32 x, i32 y)
{
    return isBuilding(window, item) ? buildingAt(x, y) == item->id
                                    : contains(item, x - window.x, y - window.y);
}

// Where a window starts.
const widget* firstFocus(heroWindow& window, const Rows& rows, const Shapes& shapes, i32 x, i32 y)
{
    if (!rows.items.empty())
        return rows.chosenItem() ? rows.chosenItem() : rows.items[0];
    for (const Choice& choice : { freeChoice(window), costlyChoice(window) }) {
        if (choice.items.size() > 1)
            return choice.items[choice.chosen < 0 ? 0 : choice.chosen];
    }
    // What is traded, recruited or gone to, from the upper left, before the
    // buttons.
    if (dynamic_cast<TTradeResourceWindow*>(&window) || dynamic_cast<TGiveResourceWindow*>(&window)
        || dynamic_cast<TBuyArtifactWindow*>(&window) || dynamic_cast<TSellArtifactWindow*>(&window)
        || dynamic_cast<TSellCreatureWindow*>(&window) || dynamic_cast<TCastleWindow*>(&window)
        || dynamic_cast<TTownGateWindow*>(&window) || dynamic_cast<t_custom_campaign_window*>(&window)) {
        const widget* corner = NULL;
        for (const widget* at = window.headWidget; at; at = at->nextWidget) {
            if (isPlace(window, at) && takesFocus(window, at) && (!corner || at->x + at->y < corner->x + corner->y))
                corner = at;
        }
        if (corner)
            return corner;
    }
    if (const widget* level = levelSliderOf(window))
        return level;
    if (dynamic_cast<TSingleSelectionWindow*>(&window)) {
        const widget* begin = window.GetWidget(TSingleSelectionWindow::BEGIN_ID);
        if (usable(begin))
            return begin;
    }

    // The way out, not the button beside it that resets the scores.
    if (dynamic_cast<THighScoreWindow*>(&window)) {
        const widget* leave = window.GetWidget(DIALOG_RETURN_OK);
        if (usable(leave))
            return leave;
    }

    const std::vector<const widget*> items = focusItems(window, rows, shapes);
    const bool menu = isMenu(window);
    const bool isMessage = &window == GetCurrentNormalDialog();
    const bool campaigns = dynamic_cast<TCampaignWindow*>(&window) != NULL;
    const widget* best = NULL;
    i32 least = 0;
    for (const widget* item : items) {
        if ((menu && !dynamic_cast<const button*>(item)) || (campaigns && !isCampaign(window, item)))
            continue;
        const Box box = boxOf(shapes, item);
        const i32 left = window.x + box.x;
        const i32 top = window.y + box.y;
        // The top line of a menu, the first campaign, a message's left button, and elsewhere
        // what is next to the pointer.
        const i32 way = menu ? top
            : campaigns ? top * SCREEN_WIDTH + left
            : isMessage ? left
                        : std::abs(left + box.width / 2 - x) + std::abs(top + box.height / 2 - y);
        if (!best || way < least) {
            best = item;
            least = way;
        }
    }
    return best;
}

// The next thing in a direction. The gap counts, and more so the way aside:
//
//     from ---gap---> +----+
//       |             | to |
//       +---aside---  +----+
const widget* nextFocus(const std::vector<const widget*>& items, const widget* from, const Rows& rows,
                        const Shapes& shapes, i32 dx, i32 dy)
{
    struct Span {
        i32 low, high;
        i32 middle() const { return (low + high) / 2; }
    };
    const auto along = [&](const widget* w) {
        const Box box = boxOf(shapes, w);
        return dy ? Span { box.y, box.y + box.height } : Span { box.x, box.x + box.width };
    };
    const auto across = [&](const widget* w) {
        const Box box = boxOf(shapes, w);
        return dy ? Span { box.x, box.x + box.width } : Span { box.y, box.y + box.height };
    };
    const widget* best = NULL;
    i32 least = 0;
    for (const widget* to : items) {
        if (to == from || (rows.has(to) && rows.has(from)))
            continue;
        const i32 way = dx + dy;
        const i32 ahead = way * (along(to).middle() - along(from).middle());
        const i32 gap = std::max(0, way > 0 ? along(to).low - along(from).high
                                            : along(from).low - along(to).high);
        const i32 aside = std::max({ 0, across(to).low - across(from).high,
                                     across(from).low - across(to).high });
        if (ahead <= 2 || aside > 2 * ahead)
            continue;
        const i32 cost = gap * 10 + aside * 40 + 2 * std::abs(across(to).middle() - across(from).middle());
        if (!best || cost < least) {
            best = to;
            least = cost;
        }
    }
    return best;
}

// The middle of a hex on the screen, as CheckSetMouseDirection counts it.
//
//     even row      <0><1><2>     half a hex to the right
//     odd row      <0><1><2>
struct Place {
    float x, y;
};

Place hexMiddle(i32 column, i32 row)
{
    const bool right = !gpCombatManager->RowIsOdd(row);
    return { static_cast<float>(COMBAT_GRID_LEFT + (column - 1) * COMBAT_HEX_WIDTH
                                + (right ? COMBAT_HEX_WIDTH / 2 : 0) + COMBAT_HEX_WIDTH / 2),
             static_cast<float>(COMBAT_GRID_TOP + row * COMBAT_HEX_ROW_STEP + COMBAT_HEX_OVERLAP / 2
                                + COMBAT_HEX_ROW_STEP / 2) };
}

// The side of an enemy that the pointer is on is the one to attack from:
//
//       +---+
//       |*  |  from the left
//       +---+
Place hexSide(i32 column, i32 row, float dx, float dy)
{
    const float kFromMiddle = 13;
    const float way = std::hypot(dx, dy);
    const Place middle = hexMiddle(column, row);
    return { middle.x + dx / way * kFromMiddle, middle.y + dy / way * kFromMiddle };
}

bool inField(i32 hex)
{
    return hex >= 0 && hex < COMBAT_GRID_CELLS
        && combatManager::GridX(hex) >= COMBAT_GRID_FIRST_PLAYABLE_COLUMN
        && combatManager::GridX(hex) <= COMBAT_GRID_LAST_PLAYABLE_COLUMN;
}

platform::FocusStep pointAt(float x, float y)
{
    platform::FocusStep step;
    step.taken = true;
    step.pointer = true;
    step.x = static_cast<i32>(x);
    step.y = static_cast<i32>(y);
    return step;
}

// The cross on the battlefield goes from hex to hex, and below the last row
// to the buttons. In each turn it starts at the creature that is to act,
// unless a stick or a mouse moved the pointer since the last step.
bool g_battleBegins = true;

platform::FocusStep stepInBattle(i32 x, i32 y, i32 dx, i32 dy)
{
    static const army* s_army = NULL;
    static bool s_early = false;
    static i32 s_x = 0;
    static i32 s_y = 0;
    heroWindow& window = *gpCombatManager->mainWindow;
    const auto go = [](platform::FocusStep step) {
        s_x = step.x;
        s_y = step.y;
        return step;
    };

    std::vector<const widget*> buttons;
    const widget* from = NULL;
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        // Not the little arrows of the text.
        if (!dynamic_cast<const button*>(at) || !takesFocus(window, at)
            || at->id == TCombatWindow::COMBAT_LOG_SCROLL_UP_ID
            || at->id == TCombatWindow::COMBAT_LOG_SCROLL_DOWN_ID)
            continue;
        buttons.push_back(at);
        if (contains(at, x - window.x, y - window.y))
            from = at;
    }
    if (from) {
        if (const widget* to = nextFocus(buttons, from, Rows(), Shapes(), dx, dy))
            return go(pointAt(window.x + to->x + to->width / 2, window.y + to->y + to->height / 2));
        if (dy >= 0)
            return go(pointAt(x, y));
    }

    i32 hex = combatManager::InCombatArea(x, y) ? gpCombatManager->GetGridIndex(x, y) : -1;
    const bool acts = !gpCombatManager->is_computer_action();
    const army* current = acts ? gpCombatManager->get_current_army() : NULL;
    const bool stayed = g_battleBegins || (std::abs(x - s_x) <= 1 && std::abs(y - s_y) <= 1);
    g_battleBegins = false;
    // What the player looked for while the enemy moved is kept.
    if (current && s_early)
        s_army = current;
    s_early = !current;
    if (current && inField(current->gridIndex) && !from && (!inField(hex) || (current != s_army && stayed)))
        hex = current->gridIndex;
    if (current)
        s_army = current;
    if (from || !inField(hex)) {
        // Up from the buttons, or from nowhere: the hex next to the pointer.
        float least = 0;
        for (i32 row = 0; row < COMBAT_GRID_ROW_COUNT; ++row) {
            for (i32 column = COMBAT_GRID_FIRST_PLAYABLE_COLUMN; column <= COMBAT_GRID_LAST_PLAYABLE_COLUMN;
                 ++column) {
                const Place middle = hexMiddle(column, row);
                const float way = std::hypot(middle.x - x, middle.y - y);
                if (!inField(hex) || way < least) {
                    hex = combatManager::GetHexIndex(column, row);
                    least = way;
                }
            }
        }
        const Place middle = hexMiddle(combatManager::GridX(hex), combatManager::GridY(hex));
        return go(pointAt(middle.x, middle.y));
    }

    const i32 column = combatManager::GridX(hex);
    const i32 row = combatManager::GridY(hex);
    const Place middle = hexMiddle(column, row);
    if (row + dy >= COMBAT_GRID_ROW_COUNT) {
        const widget* to = NULL;
        for (const widget* at : buttons) {
            const auto way = [&](const widget* w) {
                return std::abs(window.x + w->x + w->width / 2 - x) + std::abs(window.y + w->y - y);
            };
            if (!to || way(at) < way(to))
                to = at;
        }
        if (to)
            return go(pointAt(window.x + to->x + to->width / 2, window.y + to->y + to->height / 2));
    }
    const i32 nextColumn = std::clamp<i32>(column + dx, COMBAT_GRID_FIRST_PLAYABLE_COLUMN,
                                           COMBAT_GRID_LAST_PLAYABLE_COLUMN);
    const i32 nextRow = std::clamp<i32>(row + dy, 0, COMBAT_GRID_ROW_COUNT - 1);
    if (nextColumn == column && nextRow == row)
        return go(pointAt(x, y));
    // An enemy is attacked from the side that the cross comes from.
    Place place = hexMiddle(nextColumn, nextRow);
    const i32 next = combatManager::GetHexIndex(nextColumn, nextRow);
    if (gpCombatManager->cell[next].HasArmy()
        && gpCombatManager->cell[next].get_army()->get_owning_side() != gpCombatManager->currArmyGroup)
        place = hexSide(nextColumn, nextRow, middle.x - place.x, middle.y - place.y);
    return go(pointAt(place.x, place.y));
}

platform::Screen screenNow()
{
    const heroWindow* top = gpWindowManager ? gpWindowManager->GetTopWindow() : NULL;
    if (!top || NoFocus::any())
        return platform::Screen::Other;
    // In a network game the keys belong to the chat.
    const TSingleSelectionWindow* files = dynamic_cast<const TSingleSelectionWindow*>(top);
    if (files && files->inScenarioOptions && (files->saveGameMode || (files->loadGameMode && !gbRemoteOn)))
        return platform::Screen::Saves;
    for (const widget* at = top->headWidget; at; at = at->nextWidget) {
        const textEntryWidget* text = dynamic_cast<const textEntryWidget*>(at);
        if (text && text->focus)
            return platform::Screen::Other;
    }
    if (gpAdvManager && top == gpAdvManager->advWindow)
        return platform::Screen::Map;
    if (gpCombatManager && top == gpCombatManager->mainWindow)
        return platform::Screen::Battle;
    if (dynamic_cast<const TSystemOptionsWindow*>(top) || dynamic_cast<const TCombatOptionsWindow*>(top))
        return platform::Screen::Options;
    if (dynamic_cast<const TTownScreenWindow*>(top))
        return platform::Screen::Town;
    if (dynamic_cast<const THeroScreenWindow*>(top))
        return platform::Screen::Hero;
    if (dynamic_cast<const TSpellbookWindow*>(top))
        return platform::Screen::Spellbook;
    if (dynamic_cast<const TOverviewWindow*>(top))
        return platform::Screen::Overview;
    return dynamic_cast<const TViewWorldWindow*>(top) ? platform::Screen::WorldView : platform::Screen::Other;
}

platform::Selected selectedNow()
{
    const playerData* player = gpGame ? gpGame->GetLocalPlayer() : NULL;
    if (!player)
        return platform::Selected::None;
    if (player->currTown != NO_TOWN_ID)
        return platform::Selected::Town;
    return player->currHero != eHeroNone ? platform::Selected::Hero : platform::Selected::None;
}

platform::Aim aimAt(i32 x, i32 y, float dx, float dy)
{
    platform::Aim aim;
    heroWindow* top = gpWindowManager ? gpWindowManager->GetTopWindow() : NULL;
    if (!top || !gpCombatManager || top != gpCombatManager->mainWindow
        || gpCombatManager->combatCommand != SELECT_ATTACK || !combatManager::InCombatArea(x, y))
        return aim;
    const i32 hex = gpCombatManager->GetGridIndex(x, y);
    if (!inField(hex) || !gpCombatManager->cell[hex].HasArmy())
        return aim;
    const Place place = hexSide(combatManager::GridX(hex), combatManager::GridY(hex), dx, dy);
    aim.taken = true;
    aim.x = static_cast<i32>(place.x);
    aim.y = static_cast<i32>(place.y);
    return aim;
}

platform::FocusStep focusFrom(i32 x, i32 y, i32 dx, i32 dy)
{
    if (gpWindowManager && gpCombatManager && gpCombatManager->mainWindow
        && gpWindowManager->GetTopWindow() == gpCombatManager->mainWindow && !NoFocus::any())
        return stepInBattle(x, y, dx, dy);
    heroWindow* window = focusWindow();
    if (!window)
        return {};
    const Rows rows = rowsOf(*window);
    const Shapes shapes = { volumesOf(*window), buildingsOf(*window) };
    const std::vector<const widget*> items = focusItems(*window, rows, shapes);
    const widget* from = NULL;
    if (platform::focusLeads) {
        from = focused(*window);
    } else if (rows.chosenItem() && focusOf(*window).scrolledAt == PointerPlace { x, y }) {
        from = rows.chosenItem();
    } else {
        for (const widget* item : items) {
            const Box box = boxOf(shapes, item);
            if (isBuilding(*window, item)) {
                if (buildingAt(x, y) == item->id)
                    from = item;
            } else if (x - window->x >= box.x && x - window->x < box.x + box.width
                && y - window->y >= box.y && y - window->y < box.y + box.height)
                from = item;
        }
    }

    // Left and right set a volume, up to its ends.
    bool setsLevel = isLevelSlider(from);
    for (const Choice& volume : shapes.volumes) {
        if (std::find(volume.items.begin(), volume.items.end(), from) == volume.items.end())
            continue;
        setsLevel = true;
        if (dx) {
            const i32 last = static_cast<i32>(volume.items.size()) - 1;
            const i32 next = std::clamp(volume.chosen + dx, 0, last);
            return focusOn(*window, volume.items[next], next != volume.chosen);
        }
    }

    // On a slider left and right click its arrows. A list takes up and down
    // as keys, up to its ends.
    if (dx && isLevelSlider(from)) {
        platform::FocusStep step = focusOn(*window, from, true);
        // The arrow at that end, a square.
        step.x += dx * (from->width - from->height) / 2;
        return step;
    }
    if (dy && rows.has(from)) {
        const i32 next = rows.chosen < 0 ? 0 : rows.chosen + dy;
        if (next >= 0 && next < rows.lines) {
            const i32 last = static_cast<i32>(rows.items.size()) - 1;
            platform::FocusStep step
                = focusOn(*window, rows.items[std::clamp(next - rows.first, 0, last)], false);
            step.key = true;
            return step;
        }
    }
    // Left and right choose, from anywhere but the buttons.
    if (dx && !dynamic_cast<const button*>(from)) {
        for (const Choice& choice : { freeChoice(*window), costlyChoice(*window) }) {
            if (choice.items.size() < 2)
                continue;
            const i32 last = static_cast<i32>(choice.items.size()) - 1;
            // Of two, the first press chooses the one on its side; more are
            // gone through from one end.
            const bool first = (dx > 0) == (last > 1);
            const i32 next = choice.chosen < 0 ? (first ? 0 : last)
                                               : std::clamp(choice.chosen + dx, 0, last);
            return focusOn(*window, choice.items[next], next != choice.chosen);
        }
    }

    const widget* to = from ? nextFocus(items, from, rows, shapes, dx, dy)
                            : firstFocus(*window, rows, shapes, x, y);
    // Left and right never leave what they set. With nothing above or below
    // it, up goes on to the left and down to the right:
    //
    //     [cancel] <--up-- [<|--#--|>] --down--> [ok]
    if (!to && dy && setsLevel)
        to = nextFocus(items, from, rows, shapes, dy, 0);
    // The arrow keys would show another town.
    if (!to && from && isTown(*window))
        to = from;
    if (!to)
        return {};
    // A list is entered at the line that is chosen.
    if (rows.has(to))
        to = rows.chosenItem() ? rows.chosenItem() : rows.items[0];
    return focusOn(*window, to, false);
}

platform::FocusStep focusKept(i32 x, i32 y)
{
    heroWindow* window = focusWindow();
    if (!window)
        return {};
    const Rows rows = rowsOf(*window);
    const bool rowsCame = !rows.items.empty() && !focusOf(*window).hadRows;
    focusOf(*window).hadRows = !rows.items.empty();
    if (!rowsCame) {
        if (const widget* item = focused(*window)) {
            // Another window on top of this one had the mouse.
            return holdsMouse(*window, item, x, y) ? platform::FocusStep()
                                                   : focusOn(*window, item, false);
        }
    }
    const Shapes shapes = { volumesOf(*window), buildingsOf(*window) };
    const widget* first = firstFocus(*window, rows, shapes, x, y);
    return first ? focusOn(*window, first, false) : platform::FocusStep();
}

// What lights or gets a frame from the game needs no second one: the line of a
// menu, a campaign, a building and what is chosen.
bool isMarked(heroWindow& window, const widget* item)
{
    if ((isMenu(window) && dynamic_cast<const button*>(item)) || isCampaign(window, item)
        || (isBuilding(window, item) && gConfig.TownOutlines))
        return true;
    for (const Choice& choice : { freeChoice(window), costlyChoice(window) }) {
        if (choice.chosen >= 0 && choice.items[choice.chosen] == item)
            return true;
    }
    return false;
}

platform::FocusFrame frameNow()
{
    platform::FocusFrame frame;
    heroWindow* window = focusWindow();
    const widget* item = window ? focused(*window) : NULL;
    if (!item)
        return frame;
    frame.exists = true;
    frame.shown = !isMarked(*window, item);
    const Box& box = focusOf(*window).box;
    frame.x = window->x + box.x;
    frame.y = window->y + box.y;
    frame.width = box.width;
    frame.height = box.height;
    return frame;
}

PointerSpot spotAt(i32 x, i32 y)
{
    PointerSpot spot;
    heroWindow* top = gpWindowManager ? gpWindowManager->GetTopWindow() : NULL;
    if (!top || !gpMouseManager)
        return spot;
    // What is chosen already needs no click, only an OK.
    const Choice choice = freeChoice(*top);
    if (choice.chosen >= 0 && contains(choice.items[choice.chosen], x - top->x, y - top->y)) {
        spot.confirms = true;
        return spot;
    }
    const TSingleSelectionWindow* files = dynamic_cast<TSingleSelectionWindow*>(top);
    // In a network game the keys belong to the chat.
    const widget* file = files && !gbRemoteOn ? rowsOf(*top).chosenItem() : NULL;
    const widget* under = clickedWidget(*top, x, y);
    // A saved game that is chosen is also meant from where nothing else is.
    const bool saves = files && (files->loadGameMode || files->saveGameMode);
    if (file && (contains(file, x - top->x, y - top->y) || (saves && !(under && takesClicks(under))))) {
        spot.confirms = true;
        // Begin does not know Return.
        if (!saves)
            spot.answer = "B";
        return spot;
    }
    const widget* found = under;
    const bool small = found
        && ((found->width <= kSmall && found->height <= kSmall) || dynamic_cast<const button*>(found));

    if (top == GetCurrentNormalDialog()) {
        const bool answers = found && answersMessage(found);
        spot.confirms = !answers;
        if (answers && small)
            spot.target = reinterpret_cast<std::uintptr_t>(found);
        return spot;
    }
    // A building has the shape of its picture.
    if (gpTownManager && top == gpTownManager->townWindow && found
        && found->id >= 0 && found->id <= DWELLING_6_UPG_ID) {
        const bool inside = x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT;
        const i32 building = inside
            ? gpTownManager->townWindow->zBuffer[y * SCREEN_WIDTH + x] : 0;
        if (building)
            spot.target = placeNumber(kTownBuilding, 0, building);
        return spot;
    }
    // These too only tell something. A choice of skills keeps its button
    // disabled until one is chosen.
    spot.confirms = !small
        && (dynamic_cast<const TLevelUpWindow*>(top) || dynamic_cast<const TCombatResultsWindow*>(top));
    if (small && takesClicks(found))
        spot.target = reinterpret_cast<std::uintptr_t>(found);
    else if (gpAdvManager && top == gpAdvManager->advWindow)
        spot.target = mapTarget(x, y);
    else if (gpCombatManager && top == gpCombatManager->mainWindow)
        spot.target = combatTarget(x, y);
    return spot;
}

}

void OfferPointerSpots(bool offer)
{
    platform::pointerSpot = offer ? spotAt : nullptr;
    platform::focusStep = offer ? focusFrom : nullptr;
    platform::keepFocus = offer ? focusKept : nullptr;
    platform::focusFrame = offer ? frameNow : nullptr;
    platform::aimAttack = offer ? aimAt : nullptr;
    platform::screenShown = offer ? screenNow : nullptr;
    platform::selected = offer ? selectedNow : nullptr;
}

void ForgetFocus(const heroWindow* window)
{
    platform::focusEnded = true;
    if (gpCombatManager && window == gpCombatManager->mainWindow)
        g_battleBegins = true;
    g_focuses.erase(std::remove_if(g_focuses.begin(), g_focuses.end(),
                                   [window](const Focus& focus) { return focus.window == window; }),
                    g_focuses.end());
}

bool TellMenuPointer(const heroWindow* window, i32& told, message& msg)
{
    if (platform::gamepad != platform::Gamepad::Leads || told >= 2 || !window || !(isMenu(*window) || dynamic_cast<const TCampaignWindow*>(window)))
        return false;
    i32 x = -SCREEN_WIDTH;
    i32 y = -SCREEN_HEIGHT;
    if (told++ == 1)
        gpMouseManager->MouseCoords(x, y);
    msg = message();
    msg.id = MESSAGE_MOUSE_MOVE;
    msg.codeX = msg.mouseX = x;
    msg.codeY = msg.mouseY = y;
    return true;
}

bool FocusLeads()
{
    return platform::focusLeads;
}

i32 PointerPeriod()
{
    return platform::gamepad == platform::Gamepad::Leads ? platform::kGamepadPeriod : platform::kMousePeriod;
}

bool EscapeCloses()
{
    return platform::gamepad != platform::Gamepad::None;
}

//     +--------+           +--------+
//     | [Arno] |           | [Bree] |  the first row still in view
//     |  Bree  |   down    |  Cove  |
//     |  Cove  |   ---->   |  Dale  |
//     +--------+           +--------+
i32 RowInView(const heroWindow& window, i32 chosen, i32 first, i32 visible)
{
    if (platform::gamepad != platform::Gamepad::Leads || chosen < 0)
        return chosen;
    const platform::ScreenPoint pointer = platform::pointerPosition();
    const platform::ScreenPoint origin = platform::windowOrigin(hwndApp);
    focusOf(window).scrolledAt = PointerPlace { pointer.x - origin.x, pointer.y - origin.y };
    return std::clamp(chosen, first, first + visible - 1);
}

i32 TownKey(i32 key)
{
    return key == KEYCODE_H ? KEYCODE_UP : key == KEYCODE_T ? KEYCODE_DOWN : key;
}

i32 HeroStep(i32 key)
{
    return key == KEYCODE_PAGE_UP ? -1 : key == KEYCODE_PAGE_DOWN ? 1 : 0;
}

i32 WorldLevelKey()
{
    return KEYCODE_U;
}

bool AsksForWholeText(const message& msg)
{
    return msg.extra == platform::kEditWholeText;
}

bool DeletesFile(const message& msg)
{
    return msg.extra == platform::kDeleteFile;
}

bool GoesBackOnly(const message& msg)
{
    return msg.extra == platform::kBackButton;
}

// The new text goes in as keystrokes, so that each kind of field applies
// its own rules to it: End, Backspace until nothing is left, then the
// characters.
bool textEntryWidget::EditWholeText()
{
    auto press = [this](i32 scanCode, u32 typed) {
        message key;
        key.id = MESSAGE_KEY_DOWN;
        key.codeX = scanCode;
        key.codeY = key.mouseX = key.mouseY = key.qualifier = 0;
        key.extra = typed;
        return OnKeyPress(key) != 0;
    };
    // A chat line that is not open takes no keys.
    if (!press(KEYCODE_END, 0))
        return false;

    std::u32string text;
    for (const char* at = Text.c_str(); *at; ++at) {
        u32 character = platform::decodeCharacter(static_cast<u8>(*at),
                                                  language::CodePage());
        // The keyboard starts empty for a text of double-byte characters.
        if (!character) {
            text.clear();
            break;
        }
        text += static_cast<char32_t>(character);
    }
    const std::u32string before = text;
    if (!platform::editText(text, bufferSize - 1) || text == before)
        return false;

    const i32 backspace = 0x0e;  // its scan code
    while (Text.length() > 0) {
        std::size_t length = Text.length();
        press(backspace, 0);
        if (Text.length() >= length)
            break;
    }
    for (char32_t character : text) {
        if (character < ' ')
            continue;
        // The field of a save's name goes by the key: of these two it
        // refuses the slash, which stands for all that it refuses.
        bool notInNames = character < 0x80
            && strchr("\\/.:*?\"<>|@%~", static_cast<char>(character)) != NULL;
        press(notInNames ? KEYCODE_SLASH : KEYCODE_A, character);
    }
    return true;
}
