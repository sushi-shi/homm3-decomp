// What the windows hold for a player without a mouse (Platform/Focus.h).
#include "focus.h"
#include "focusitems.h"

#include "Platform/Focus.h"
#include "Platform/Gamepad.h"

#include "adventuremapwindow.h"
#include "adventureoptionswindow.h"
#include "advmgr.h"
#include "army.h"
#include "armygrp_split.h"
#include "border.h"
#include "button.h"
#include "campaign.h"
#include "campaignbrief.h"
#include "campaignwindow.h"
#include "castle.h"
#include "cmbtmgr.h"
#include "combatoptionswindow.h"
#include "combatresultswindow.h"
#include "combatwindow.h"
#include "customcampaignwindow.h"
#include "dialogbox.h"
#include "game.h"
#include "gamepad.h"
#include "gametypewindow.h"
#include "hero.h"
#include "hiscore.h"
#include "iconwdgt.h"
#include "kb.h"
#include "kbwin.h"
#include "levelupwindow.h"
#include "mainmenu.h"
#include "mousemgr.h"
#include "overview.h"
#include "prefs.h"
#include "puzzlewindow.h"
#include "recruit.h"
#include "resourcedisplay.h"
#include "sacrifice_window.h"
#include "singleselectionwindow.h"
#include "slider.h"
#include "soundmgr.h"
#include "strip.h"
#include "swapmgr.h"
#include "systemoptionswindow.h"
#include "textntry.h"
#include "textscroller.h"
#include "textwdgt.h"
#include "towngatewindow.h"
#include "townmgr.h"
#include "tradpost.h"
#include "viewarmywindow.h"
#include "viewwrld.h"
#include "window.h"
#include "winmgr.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <typeinfo>
#include <vector>

// Defined in kb.cpp.
TDialogBox* GetCurrentNormalDialog();
extern i32 giNormalDialogMBType;

namespace {

// Larger ones are backgrounds. Buttons all count.
const i32 kSmall = 200;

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

    bool has(const widget* item) const
    {
        return std::find(items.begin(), items.end(), item) != items.end();
    }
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
    rows.lines = static_cast<i32>(files->SelectionHeaders.size());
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

// A territory on the map of a campaign, whose scenario can be next.
bool isTerritory(const heroWindow& window, const widget* found)
{
    return dynamic_cast<const TCampaignBrief*>(&window) && found && found->id >= TCampaignBrief::MAP_ENABLED_1_ID
        && found->id <= TCampaignBrief::MAP_ENABLED_32_ID;
}

// Things of any shape, which their window finds by the pixel.
bool isShape(const heroWindow& window, const widget* found)
{
    return isBuilding(window, found) || isTerritory(window, found);
}

// The building or territory at a place of the picture, -1 for none.
i32 shapeAt(const heroWindow& window, i32 x, i32 y)
{
    if (x < 0 || x >= SCREEN_WIDTH || y < 0 || y >= SCREEN_HEIGHT)
        return -1;
    const i32 place = y * SCREEN_WIDTH + x;
    if (const TCampaignBrief* brief = dynamic_cast<const TCampaignBrief*>(&window))
        return brief->zBuffer[place] - (brief->zBuffer[place] ? 0 : 1);
    return gpTownManager->townWindow->zBuffer[place] - 1;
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
    if (!isTown(window) && !dynamic_cast<TCampaignBrief*>(&window))
        return buildings;
    const i32 last = std::max<i32>(DWELLING_6_UPG_ID, TCampaignBrief::MAP_ENABLED_32_ID);
    struct Seen {
        i32 left = SCREEN_WIDTH, top = SCREEN_HEIGHT, right = -1, bottom = -1;
        i32 x = 0, y = 0;  // sums, below 480000 * 800
        i32 count = 0;
        i32 least = 0, bestX = -1, bestY = -1;
    };
    std::vector<Seen> seen(last + 1);
    const auto each = [&](const auto& act) {
        for (i32 y = 0; y < SCREEN_HEIGHT; ++y) {
            for (i32 x = 0; x < SCREEN_WIDTH; ++x) {
                const i32 id = shapeAt(window, x, y);
                if (id >= 0 && id <= last)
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
        const bool inside = shapeAt(window, x - 2, y) == id && shapeAt(window, x + 2, y) == id
            && shapeAt(window, x, y - 2) == id && shapeAt(window, x, y + 2) == id;
        const i32 way = wayX * wayX + wayY * wayY + (inside ? 0 : SCREEN_WIDTH * SCREEN_WIDTH);
        if (s.bestX < 0 || way < s.least) {
            s.least = way;
            s.bestX = x;
            s.bestY = y;
        }
    });
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        if (!isShape(window, at) || !usable(at) || seen[at->id].count == 0)
            continue;
        Seen& s = seen[at->id];
        buildings.push_back({ at, { s.left, s.top, s.right - s.left + 1, s.bottom - s.top + 1 },
                              s.bestX, s.bestY });
        s.count = 0;
    }
    // A single territory is no choice.
    if (!isTown(window) && buildings.size() < 2)
        buildings.clear();
    return buildings;
}

// Things that are not simply the size of their widget.
struct Shapes {
    std::vector<Choice> volumes;
    std::vector<Building> buildings;
};

// Where a thing lies for the arrows. A volume is one thing, whatever it is set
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

bool isMarket(const heroWindow& window)
{
    return dynamic_cast<const TTradeResourceWindow*>(&window) || dynamic_cast<const TGiveResourceWindow*>(&window)
        || dynamic_cast<const TBuyArtifactWindow*>(&window) || dynamic_cast<const TSellArtifactWindow*>(&window)
        || dynamic_cast<const TSellCreatureWindow*>(&window);
}

// The bar of what the player owns, which many windows have.
bool isResource(const heroWindow& window, const widget* found)
{
    if (!(dynamic_cast<const TTownScreenWindow*>(&window) || dynamic_cast<const TOverviewWindow*>(&window)
          || dynamic_cast<const TCastleWindow*>(&window) || dynamic_cast<const THallWindow*>(&window)
          || dynamic_cast<const TMageGuildWindow*>(&window)))
        return false;
    return found->id >= TResourceDisplay::WOOD_ICON_ID && found->id <= TResourceDisplay::GOLD_ICON_ID;
}

// A building that the hall offers. Its mark lies on the picture:
//
//     +---------------+
//     |  picture    x |
//     +---------------+
//     |     name      |
//     +---------------+
bool isOffer(const heroWindow& window, const widget* found)
{
    return dynamic_cast<const THallWindow*>(&window) && found->id >= CASTLE_BUILD_ICON_FIRST_ID
        && found->id < CASTLE_BUILD_ICON_FIRST_ID + CASTLE_HALL_SLOT_COUNT;
}

// Pictures of a window that only inform: a hint when the mouse is over them, a
// text with the right button, and nothing for a click. Their buttons, and the
// choices of some, do take the focus.
bool onlyInforms(const heroWindow& window, const widget* found)
{
    if (dynamic_cast<const TTavernWindow*>(&window) || dynamic_cast<const TThievesGuildWindow*>(&window)
        || dynamic_cast<const TBlacksmithWindow*>(&window) || dynamic_cast<const TShipWindow*>(&window)
        || dynamic_cast<const TBuyBuildWindow*>(&window) || dynamic_cast<const TViewArmyWindow*>(&window)
        || dynamic_cast<const TPuzzleWindow*>(&window) || dynamic_cast<const TSplitWindow*>(&window)
        || dynamic_cast<const TCombatResultsWindow*>(&window) || dynamic_cast<const TLevelUpWindow*>(&window)
        // The coins of a price. The creatures beside the high scores.
        || dynamic_cast<const TRecruitWindow*>(&window) || dynamic_cast<const THighScoreWindow*>(&window))
        return true;
    if (isResource(window, found))
        return true;
    // Of a building that the hall offers the picture stands for the others.
    if (dynamic_cast<const THallWindow*>(&window))
        return !isOffer(window, found);
    // The flags and the size of a scenario.
    if (dynamic_cast<const TCampaignBrief*>(&window))
        return true;
    if (dynamic_cast<const TSingleSelectionWindow*>(&window))
        return found->id == TSingleSelectionWindow::WHICHMAP_ID;
    // The flag of a garrison's owner and the picture above.
    if (dynamic_cast<const type_garrison_base_window*>(&window))
        return true;
    // What grows each week, the hall and the fort beside the town's name.
    if (dynamic_cast<const TTownScreenWindow*>(&window))
        return found->id < TTownScreenWindow::TOWN_0_ID || found->id > TTownScreenWindow::TOWN_2_ID;
    // Mines and dwellings on the map, and what grows each week in a town.
    if (dynamic_cast<const TOverviewWindow*>(&window)) {
        const i32 id = (found->id - OVERVIEW_ROW_FIRST_ID) % OVERVIEW_ROW_STRIDE;
        return found->id < OVERVIEW_ROW_FIRST_ID
            || (id >= OVERVIEW_TOWN_GROWTH_ICON_FIRST_ID && id < OVERVIEW_TOWN_SUMMONING_PORTAL_ICON_ID);
    }
    return false;
}

// The difficulty of a campaign's scenario, which has buttons of its own.
bool isDifficulty(const heroWindow& window, const widget* found)
{
    return dynamic_cast<const TCampaignBrief*>(&window) && found->id >= TCampaignBrief::DIFFICULTY_EASY_ID
        && found->id <= TCampaignBrief::DIFFICULTY_IMPOSSIBLE_ID;
}

// The pictures of the deal below a market: a click does nothing.
bool isDeal(const heroWindow& window, const widget* found)
{
    if (!isMarket(window))
        return false;
    for (i32 id : { MARKET_OFFER_RESOURCE_ID, MARKET_OFFER_ARTIFACT_ID, MARKET_OFFER_CREATURE_ID,
                    MARKET_RECEIVE_RESOURCE_ID, MARKET_RECEIVE_ARTIFACT_ID }) {
        if (found->id == id)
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

    if (isMarket(window))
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
            || (!carriesArtifact() && within(kSwapRolloverHeroLeft, kSwapRolloverHeroRight))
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
    if (!usable(found) || found->id == NO_WIDGET_ID || isEdge(window, found) || isDeal(window, found)
        || isDifficulty(window, found))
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
        // The chat of two heroes lies on the line of hints, which stays empty
        // while the chat has the keys.
        if (levelSliderOf(window) || dynamic_cast<const TSwapWindow*>(&window))
            return false;
    } else if (!dynamic_cast<const button*>(found) && !isCampaign(window, found)) {
        if (onlyInforms(window, found))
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

bool isDrawn(const widget* found)
{
    return found && (found->status & widget::WIDGET_DRAWN);
}

// The two armies of a garrison, of creatures that join, or of the skeleton
// transformer. A frame lies on the picture of each place and is drawn when the
// place is chosen.
struct Slot {
    const widget* picture;
    const widget* frame;
    bool isEmpty;
};

std::vector<Slot> slotsOf(heroWindow& window)
{
    std::vector<Slot> slots;
    if (dynamic_cast<const type_garrison_base_window*>(&window)) {
        const auto add = [&](i32 picture, i32 frame) {
            const widget* seen = window.GetWidget(picture);
            slots.push_back({ seen, window.GetWidget(frame), !isDrawn(seen) });
        };
        for (i32 i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
            add(STRIP_TOP_ICON_ID + i, STRIP_TOP_SELECTOR_ID + i);
            add(STRIP_BOTTOM_ICON_ID + i, STRIP_BOTTOM_SELECTOR_ID + i);
        }
    } else if (dynamic_cast<const type_skeleton_window*>(&window)) {
        // The frame's number follows the picture's. The game leaves the right
        // army's pictures drawn at first, but only a creature has a hint.
        for (const widget* at = window.headWidget; at; at = at->nextWidget) {
            const widget* frame = isPlace(window, at) ? window.GetWidget(at->id + 1) : NULL;
            if (frame && isPlace(window, frame) && frame->x == at->x && frame->y == at->y)
                slots.push_back({ at, frame, !at->get_help_text() });
        }
    }
    return slots;
}

// An empty place of an army is of use only while something is chosen that can
// go there.
bool isIdlePlace(heroWindow& window, const widget* found)
{
    typedef TTownScreenWindow Town;
    const strip* army = NULL;
    i32 first = 0;
    if (isTown(window)) {
        if (found->id >= Town::TOWN_GARRISON_0_SELECTOR_ID && found->id <= Town::TOWN_GARRISON_6_SELECTOR_ID) {
            army = gpTownManager->garrisonStrip;
            first = Town::TOWN_GARRISON_0_SELECTOR_ID;
        } else if (found->id >= Town::HERO_ARMY_0_SELECTOR_ID && found->id <= Town::HERO_ARMY_6_SELECTOR_ID) {
            army = gpTownManager->heroStrip;
            first = Town::HERO_ARMY_0_SELECTOR_ID;
        } else if (found->id == Town::GARRISON_PORTRAIT_SELECTOR_ID) {
            if (gpTownManager->currTown->garrisonHero != eHeroNone)
                return false;
        } else if (found->id == Town::VISITING_PORTRAIT_SELECTOR_ID) {
            if (gpTownManager->currTown->occupyingHero != eHeroNone)
                return false;
        } else {
            return false;
        }
        if (army && army->m_group && army->m_group->armies[found->id - first] != eCreatureNone)
            return false;
        for (const widget* at = window.headWidget; at; at = at->nextWidget) {
            if (isTownPlace(window, at) && (at->status & widget::WIDGET_DRAWN))
                return false;
        }
        return true;
    }
    if (dynamic_cast<const TSwapWindow*>(&window))
        // The buttons that split work while a creature is chosen.
        return found->id >= kSwapRolloverLeftArmy0 && found->id <= kSwapRolloverRightArmy6 && !isDrawn(found)
            && !usable(window.GetWidget(kSwapSplitLeft)) && !usable(window.GetWidget(kSwapSplitRight));
    const std::vector<Slot> slots = slotsOf(window);
    for (const Slot& slot : slots) {
        if (slot.picture == found || slot.frame == found)
            return slot.isEmpty
                && std::none_of(slots.begin(), slots.end(), [](const Slot& other) { return isDrawn(other.frame); });
    }
    // The place is the frame, drawn when it is chosen; the creature is below it.
    typedef THeroScreenWindow Hero;
    return dynamic_cast<const Hero*>(&window) && found->id >= Hero::ARMY_SLOT_0_ID
        && found->id <= Hero::ARMY_SLOT_6_ID && giHeroScreenSrcIndex == Hero::HERO_SCREEN_NO_ARMY_SLOT
        && !isDrawn(window.GetWidget(found->id - Hero::ARMY_SLOT_0_ID + Hero::ARMY_PORTRAIT_FIRST_ID));
}

std::vector<const widget*> focusItems(heroWindow& window, const Rows& rows, const Shapes& shapes)
{
    const bool isMessage = &window == GetCurrentNormalDialog();
    std::vector<const widget*> items = rows.items;
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        if (isShape(window, at) || isIdlePlace(window, at))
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

// The maps and the battlefield keep the pointer and the arrow keys.
heroWindow* focusWindow()
{
    heroWindow* top = gpWindowManager ? gpWindowManager->GetTopWindow() : NULL;
    if (!top || NoFocus::any() || (gpAdvManager && top == gpAdvManager->advWindow)
        || (gpCombatManager && top == gpCombatManager->mainWindow)
        || dynamic_cast<TViewWorldWindow*>(top))
        return NULL;
    return top;
}

// Every open window keeps its focus while another is on top of it.
struct Focus {
    const heroWindow* window;
    const widget* item;
    bool hadRows;
    Box building;  // around the item when it is one, from the window's corner
};
std::vector<Focus> g_focuses;

Focus& focusOf(const heroWindow& window)
{
    for (Focus& focus : g_focuses) {
        if (focus.window == &window)
            return focus;
    }
    g_focuses.push_back({ &window, NULL, false, { 0, 0, 0, 0 } });
    return g_focuses.back();
}

// The field that has the window's keys, if one has.
const widget* typedField(heroWindow& window)
{
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        const textEntryWidget* field = dynamic_cast<const textEntryWidget*>(at);
        if (field && field->focus && usable(field))
            return field;
    }
    return NULL;
}

// The focused thing, or NULL when it is gone or has no use now. The game moves
// it too: another row is chosen, or Return goes on to the next field.
const widget* focused(heroWindow& window, const Rows& rows)
{
    const widget* item = focusOf(window).item;
    if (rows.has(item) && rows.chosenItem())
        return rows.chosenItem();
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        if (at != item)
            continue;
        if (!usable(at))
            return NULL;
        const widget* field = dynamic_cast<const textEntryWidget*>(at) ? typedField(window) : NULL;
        return field && takesFocus(window, field) ? field : at;
    }
    return NULL;
}

platform::FocusStep focusOn(heroWindow& window, const widget* item, bool click)
{
    platform::FocusStep step;
    step.taken = true;
    // A field gets the keys with the focus.
    step.click = click || (dynamic_cast<const textEntryWidget*>(item) && item != typedField(window));
    step.x = window.x + item->x + item->width / 2;
    step.y = window.y + item->y + item->height / 2;
    Focus& focus = focusOf(window);
    focus.item = item;
    if (isShape(window, item)) {
        for (const Building& building : buildingsOf(window)) {
            if (building.item != item)
                continue;
            focus.building = building.box;
            step.x = building.x;
            step.y = building.y;
        }
    }
    return step;
}

// The mouse is still on the focused thing.
bool holdsMouse(const heroWindow& window, const widget* item, i32 x, i32 y)
{
    return isShape(window, item) ? shapeAt(window, x, y) == item->id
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
    // What is traded, recruited, built or gone to, from the upper left, before the
    // buttons.
    if (isMarket(window) || dynamic_cast<TCastleWindow*>(&window) || dynamic_cast<THallWindow*>(&window)
        || dynamic_cast<TTownGateWindow*>(&window) || dynamic_cast<t_custom_campaign_window*>(&window)) {
        const widget* corner = NULL;
        for (const widget* at = window.headWidget; at; at = at->nextWidget) {
            if ((isPlace(window, at) || isOffer(window, at)) && takesFocus(window, at)
                && (!corner || at->x + at->y < corner->x + corner->y))
                corner = at;
        }
        if (corner)
            return corner;
    }
    if (const widget* level = levelSliderOf(window))
        return level;
    if (const widget* field = typedField(window); field && takesFocus(window, field))
        return field;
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
//
// Left and right stay in a row of buttons while it goes on, also past one that
// is disabled, though something above or below may be nearer:
//
//             [<|----#----|>]
//     [maximum]  (recruit)  [cancel]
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
    const auto inRow = [&](const widget* w) {
        return dx && dynamic_cast<const button*>(from) && dynamic_cast<const button*>(w)
            && w->y == from->y && w->height == from->height && dx * (w->x - from->x) > 0;
    };
    const bool rowGoesOn = std::any_of(items.begin(), items.end(), inRow);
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
        if (ahead <= 2 || aside > 2 * ahead || (rowGoesOn && aside > 0))
            continue;
        const i32 cost = gap * 10 + aside * 40 + 2 * std::abs(across(to).middle() - across(from).middle());
        if (!best || cost < least) {
            best = to;
            least = cost;
        }
    }
    return best;
}

// The middle of a hex on the screen (combatManager::GenerateMap).
struct Place {
    float x, y;
};

Place hexMiddle(i32 column, i32 row)
{
    const hexcell& hex = gpCombatManager->GetCell(column, row);
    return { static_cast<float>(hex.refX), static_cast<float>(hex.hexULY + hex.fullHexBRY) / 2 };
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

// The battlefield is on top, and nobody types in its chat.
bool PLATFORM_CALL isBattle()
{
    return gpWindowManager && gpCombatManager && gpCombatManager->mainWindow
        && gpWindowManager->GetTopWindow() == gpCombatManager->mainWindow && !NoFocus::any()
        && !typedField(*gpCombatManager->mainWindow);
}

// Where the last step on the battlefield went. The mouse's place is even.
struct BattlePlace {
    bool exists = false;
    i32 x = 0;
    i32 y = 0;
    // Whose turn it was then, and whether the enemy still moved.
    const army* turn = NULL;
    bool early = false;
    bool isAt(i32 atX, i32 atY) const
    {
        return exists && std::abs(atX - x) <= 1 && std::abs(atY - y) <= 1;
    }
};
BattlePlace g_battlePlace;

// The arrows on the battlefield go from hex to hex, and below the last row to
// the buttons. In each turn they start at the creature that is to act, unless
// the mouse moved the pointer since the last step.

platform::FocusStep stepInBattle(i32 x, i32 y, i32 dx, i32 dy)
{
    heroWindow& window = *gpCombatManager->mainWindow;
    const auto go = [](platform::FocusStep step) {
        g_battlePlace.exists = true;
        g_battlePlace.x = step.x;
        g_battlePlace.y = step.y;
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

    const i32 under = combatManager::InCombatArea(x, y) ? gpCombatManager->GetGridIndex(x, y) : -1;
    i32 hex = under;
    const bool acts = !gpCombatManager->is_computer_action();
    const army* current = acts ? gpCombatManager->get_current_army() : NULL;
    const bool stayed = !g_battlePlace.exists || g_battlePlace.isAt(x, y);
    // What the player looked for while the enemy moved is kept.
    if (current && g_battlePlace.early)
        g_battlePlace.turn = current;
    g_battlePlace.early = !current;
    if (current && inField(current->gridIndex) && !from
        && (!inField(hex) || (current != g_battlePlace.turn && stayed)))
        hex = current->gridIndex;
    if (current)
        g_battlePlace.turn = current;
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
    // At the edge, the pointer may still have to come to the creature.
    if (nextColumn == column && nextRow == row)
        return go(hex == under ? pointAt(x, y) : pointAt(middle.x, middle.y));
    // An enemy is attacked from the side that the arrows come from.
    Place place = hexMiddle(nextColumn, nextRow);
    const i32 next = combatManager::GetHexIndex(nextColumn, nextRow);
    if (gpCombatManager->cell[next].HasArmy()
        && gpCombatManager->cell[next].get_army()->get_owning_side() != gpCombatManager->currArmyGroup)
        place = hexSide(nextColumn, nextRow, middle.x - place.x, middle.y - place.y);
    return go(pointAt(place.x, place.y));
}

platform::FocusStep PLATFORM_CALL focusFrom(i32 dx, i32 dy)
{
    if (isBattle()) {
        i32 x, y;
        gpMouseManager->MouseCoords(x, y);
        return stepInBattle(x, y, dx, dy);
    }
    heroWindow* window = focusWindow();
    if (!window)
        return {};
    const Rows rows = rowsOf(*window);
    const Shapes shapes = { volumesOf(*window), buildingsOf(*window) };
    const std::vector<const widget*> items = focusItems(*window, rows, shapes);
    const widget* from = focused(*window, rows);
    if (!from) {
        const widget* first = firstFocus(*window, rows, shapes, 0, 0);
        return first ? focusOn(*window, first, false) : platform::FocusStep();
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
    // Left and right choose, from anywhere but the buttons and a map.
    if (dx && !dynamic_cast<const button*>(from) && !isTerritory(*window, from)) {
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

    const widget* to = nextFocus(items, from, rows, shapes, dx, dy);
    // Left and right never leave what they set. With nothing above or below
    // it, up goes on to the left and down to the right:
    //
    //     [cancel] <--up-- [<|--#--|>] --down--> [ok]
    if (!to && dy && setsLevel)
        to = nextFocus(items, from, rows, shapes, dy, 0);
    // At the edge the focus stays. The key would be one of the window's own,
    // which shows another town or turns a page.
    if (!to)
        to = from;
    // A list is entered at the line that is chosen.
    if (rows.has(to) && !rows.has(from))
        to = rows.chosenItem() ? rows.chosenItem() : rows.items[0];
    // And so is a choice.
    for (const Choice& choice : { freeChoice(*window), costlyChoice(*window) }) {
        if (choice.chosen >= 0 && choice.has(to) && !choice.has(from))
            to = choice.items[choice.chosen];
    }
    return focusOn(*window, to, false);
}

// The things as they are read. Of a list or a volume only the chosen one
// counts, as the arrows go through those.
//
//     [1] [2]   [3]
//     [4]  [list]  [6]
//          [ 5  ]
std::vector<const widget*> readingOrder(heroWindow& window, const Rows& rows, const Shapes& shapes)
{
    std::vector<const widget*> items = focusItems(window, rows, shapes);
    const auto keepOne = [&items](const std::vector<const widget*>& group, const widget* kept) {
        items.erase(std::remove_if(items.begin(), items.end(), [&](const widget* item) {
            return item != kept && std::find(group.begin(), group.end(), item) != group.end();
        }), items.end());
    };
    if (!rows.items.empty())
        keepOne(rows.items, rows.chosenItem() ? rows.chosenItem() : rows.items[0]);
    for (const Choice& volume : shapes.volumes) {
        if (!volume.items.empty())
            keepOne(volume.items, volume.items[volume.chosen < 0 ? 0 : volume.chosen]);
    }
    const auto middle = [&](const widget* item) {
        const Box box = boxOf(shapes, item);
        return box.y + box.height / 2;
    };
    std::stable_sort(items.begin(), items.end(),
                     [&](const widget* a, const widget* b) { return middle(a) < middle(b); });
    // Those within half a height of the first are on its line.
    for (auto line = items.begin(); line != items.end();) {
        const i32 end = middle(*line) + std::max(boxOf(shapes, *line).height / 2, 4);
        const auto next = std::find_if(line, items.end(),
                                       [&](const widget* item) { return middle(item) >= end; });
        std::stable_sort(line, next, [&](const widget* a, const widget* b) {
            return boxOf(shapes, a).x < boxOf(shapes, b).x;
        });
        line = next;
    }
    return items;
}

platform::FocusStep PLATFORM_CALL focusAfter(i32 way)
{
    heroWindow* window = focusWindow();
    if (!window)
        return {};
    const Rows rows = rowsOf(*window);
    const Shapes shapes = { volumesOf(*window), buildingsOf(*window) };
    const std::vector<const widget*> items = readingOrder(*window, rows, shapes);
    if (items.empty())
        return {};
    const i32 count = static_cast<i32>(items.size());
    const auto at = std::find(items.begin(), items.end(), focused(*window, rows));
    const i32 next = at == items.end() ? (way > 0 ? 0 : count - 1)
                                       : (static_cast<i32>(at - items.begin()) + way + count) % count;
    return focusOn(*window, items[next], false);
}

platform::FocusStep PLATFORM_CALL focusKept(i32 x, i32 y)
{
    heroWindow* window = focusWindow();
    if (!window)
        return {};
    const Rows rows = rowsOf(*window);
    const bool rowsCame = !rows.items.empty() && !focusOf(*window).hadRows;
    focusOf(*window).hadRows = !rows.items.empty();
    if (!rowsCame) {
        if (const widget* item = focused(*window, rows)) {
            focusOf(*window).item = item;
            // Another window on top of this one had the mouse.
            return holdsMouse(*window, item, x, y) ? platform::FocusStep()
                                                   : focusOn(*window, item, false);
        }
    }
    const Shapes shapes = { volumesOf(*window), buildingsOf(*window) };
    const widget* first = firstFocus(*window, rows, shapes, x, y);
    return first ? focusOn(*window, first, false) : platform::FocusStep();
}

// Not where creatures are recruited: the arrows are its slider's.
bool PLATFORM_CALL offersChoice()
{
    heroWindow* window = focusWindow();
    return window && (freeChoice(*window).items.size() > 1
                      || (dynamic_cast<TTavernWindow*>(window) && costlyChoice(*window).items.size() > 1));
}

platform::FocusPress PLATFORM_CALL pressNow()
{
    platform::FocusPress press;
    if (isBattle()) {
        // Only what the arrows point at: Return also ends the placement.
        i32 x, y;
        gpMouseManager->MouseCoords(x, y);
        press.taken = g_battlePlace.isAt(x, y);
        return press;
    }
    heroWindow* window = focusWindow();
    if (!window)
        return press;
    const Rows rows = rowsOf(*window);
    const widget* item = focused(*window, rows);
    if (!item)
        return press;
    press.taken = true;
    // What is chosen already needs no click, only an OK. A click on a slider
    // would set it.
    const Choice choice = freeChoice(*window);
    if ((choice.chosen >= 0 && choice.items[choice.chosen] == item) || isLevelSlider(item)
        || item == typedField(*window)) {
        press.key = "Return";
    } else if (rows.chosenItem() == item) {
        // Begin does not know Return, but where games are saved and loaded.
        const TSingleSelectionWindow* files = dynamic_cast<TSingleSelectionWindow*>(window);
        press.key = files->loadGameMode || files->saveGameMode ? "Return" : "B";
    }
    return press;
}

bool PLATFORM_CALL fieldTakesKey(platform::FieldKey key)
{
    heroWindow* window = focusWindow();
    const widget* field = window ? typedField(*window) : NULL;
    if (!field)
        return false;
    // The name of a saved game and the numbers of a divided army have no use
    // for Tab. In the other windows it goes through the fields or to the chat.
    if (key == platform::FieldKey::Tab)
        return gbRemoteOn || !(dynamic_cast<TSingleSelectionWindow*>(window) || levelSliderOf(*window));
    // The name can be typed while the list has the focus.
    const Rows rows = rowsOf(*window);
    const widget* item = focused(*window, rows);
    return item == field || rows.has(item);
}

// What lights or gets a frame from the game needs no second one: the line of a
// menu, a campaign and a building with its outline. These follow the focus. The
// frame of what is chosen does not, so that thing gets one too.
bool isMarked(heroWindow& window, const widget* item)
{
    return (isMenu(window) && dynamic_cast<const button*>(item)) || isCampaign(window, item)
        || (isBuilding(window, item) && gConfig.TownOutlines);
}

platform::FocusFrame PLATFORM_CALL frameNow()
{
    platform::FocusFrame frame;
    heroWindow* window = focusWindow();
    const Rows rows = window ? rowsOf(*window) : Rows();
    const widget* item = window ? focused(*window, rows) : NULL;
    if (!item)
        return frame;
    frame.exists = true;
    frame.shown = !isMarked(*window, item);
    Box box = isShape(*window, item) ? focusOf(*window).building
                                        : boxOf({ volumesOf(*window), {} }, item);
    // The numbers of players before a row take no clicks but are part of it.
    if (rows.has(item)) {
        const i32 numbers = 32;
        box.x -= numbers;
        box.width += numbers;
    }
    if (isOffer(*window, item)) {
        if (const widget* name = window->GetWidget(item->id - CASTLE_BUILD_ICON_FIRST_ID
                                                   + CASTLE_BUILD_FRAME_FIRST_ID))
            box.height = name->y + name->height - box.y;
    }
    frame.x = window->x + box.x;
    frame.y = window->y + box.y;
    frame.width = box.width;
    frame.height = box.height;
    return frame;
}

}

void OfferFocus(bool offer)
{
    platform::focusStep = offer ? focusFrom : nullptr;
    platform::focusNext = offer ? focusAfter : nullptr;
    platform::keepFocus = offer ? focusKept : nullptr;
    platform::focusPress = offer ? pressNow : nullptr;
    platform::fieldTakes = offer ? fieldTakesKey : nullptr;
    platform::focusFrame = offer ? frameNow : nullptr;
    platform::arrowsLead = offer ? offersChoice : nullptr;
    platform::arrowsPoint = offer ? isBattle : nullptr;
}

void ForgetFocus(const heroWindow* window)
{
    platform::focusEnded = true;
    if (gpCombatManager && window == gpCombatManager->mainWindow)
        g_battlePlace = BattlePlace();
    g_focuses.erase(std::remove_if(g_focuses.begin(), g_focuses.end(),
                                   [window](const Focus& focus) { return focus.window == window; }),
                    g_focuses.end());
}

bool FocusLeads()
{
    return platform::focusLeads;
}

bool TellMenuPointer(const heroWindow* window, i32& told, message& msg)
{
    // A town takes the outline away with each press, and with what it opens.
    if (window && isTown(*window) && msg.id != MESSAGE_NONE && msg.id != MESSAGE_MOUSE_MOVE)
        told = 0;
    const bool leads = platform::focusLeads || platform::gamepad == platform::Gamepad::Leads;
    if (!leads || told >= 2 || !window
        || !(isMenu(*window) || isTown(*window) || dynamic_cast<const TCampaignWindow*>(window)))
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

bool PointerDrawnApart(i32& x, i32& y)
{
    if (!platform::drawnPointer.held)
        return false;
    // As MouseCoords has it.
    x = platform::drawnPointer.x & ~1;
    y = platform::drawnPointer.y;
    return true;
}

namespace focusitems {

bool offered()
{
    return focusWindow() != NULL;
}

const widget* clicked(const heroWindow& window, i32 x, i32 y)
{
    return clickedWidget(window, x, y);
}

bool takesClicks(const widget* found)
{
    return ::takesClicks(found);
}

bool isChosen(heroWindow& window, i32 x, i32 y)
{
    const Choice choice = freeChoice(window);
    return choice.chosen >= 0 && contains(choice.items[choice.chosen], x - window.x, y - window.y);
}

const widget* chosenRow(heroWindow& window)
{
    return rowsOf(window).chosenItem();
}

platform::FocusStep stepOnField(i32 x, i32 y, i32 dx, i32 dy)
{
    return isBattle() ? stepInBattle(x, y, dx, dy) : platform::FocusStep();
}

platform::FocusStep attackFrom(i32 x, i32 y, float dx, float dy)
{
    const i32 hex = isBattle() && combatManager::InCombatArea(x, y) ? gpCombatManager->GetGridIndex(x, y) : -1;
    if (!inField(hex) || !gpCombatManager->cell[hex].HasArmy())
        return {};
    const Place place = hexSide(combatManager::GridX(hex), combatManager::GridY(hex), dx, dy);
    return pointAt(place.x, place.y);
}

}
