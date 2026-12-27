// What a gamepad's sticks and buttons need to know of the game
// (Platform/Gamepad.h).
#include "gamepad.h"

#include "Platform/Focus.h"
#include "Platform/Gamepad.h"

#include "adventuremapwindow.h"
#include "advmgr.h"
#include "army.h"
#include "border.h"
#include "cmbtmgr.h"
#include "combatoptionswindow.h"
#include "combatresultswindow.h"
#include "combatwindow.h"
#include "dialogbox.h"
#include "drawing.h"
#include "focus.h"
#include "focusitems.h"
#include "game.h"
#include "hero.h"
#include "kb.h"
#include "kbwin.h"
#include "levelupwindow.h"
#include "message.h"
#include "mousemgr.h"
#include "overview.h"
#include "prefs.h"
#include "singleselectionwindow.h"
#include "slider.h"
#include "spellbookwindow.h"
#include "systemoptionswindow.h"
#include "textntry.h"
#include "textscroller.h"
#include "townmgr.h"
#include "viewwrld.h"
#include "window.h"
#include "winmgr.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

// Defined in kb.cpp.
TDialogBox* GetCurrentNormalDialog();
extern i32 giNormalDialogMBType;

namespace {

heroWindow* topWindow()
{
    return gpWindowManager ? gpWindowManager->GetTopWindow() : NULL;
}

bool isMap(const heroWindow& window)
{
    return gpAdvManager && &window == gpAdvManager->advWindow;
}

bool isBattle(const heroWindow& window)
{
    return gpCombatManager && &window == gpCombatManager->mainWindow;
}

// --- What a click would act on ----------------------------------------------------

using platform::PointerSpot;

// Larger ones are easy to hit, and most are backgrounds. Buttons all count.
const i32 kSmall = 200;

// Numbers for what is no object of its own. A pointer is even.
enum { kMapSquare = 1, kCombatHex = 2, kTownBuilding = 3 };

std::uintptr_t placeNumber(i32 kind, i32 a, i32 b)
{
    // The squares left of the map count below zero.
    const i32 row = 0x1000;
    return static_cast<std::uintptr_t>((kind * row + a + row / 2) * row + b) * 2 + 1;
}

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

// Every enemy, in reach or not, and otherwise what the pointer's picture shows.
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

std::uintptr_t mapTarget(i32 x, i32 y)
{
    if (gpAdvManager->InMapArea(x, y)
        && gpMouseManager->GetSet() == mouseManager::ADVENTURE_SET
        && adventureAction(gpMouseManager->GetFrame()))
        return placeNumber(kMapSquare, gpAdvManager->lastHoverX, gpAdvManager->lastHoverY);
    return 0;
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

bool contains(const heroWindow& window, const widget* found, i32 x, i32 y)
{
    x -= window.x;
    y -= window.y;
    return x >= found->x && y >= found->y && x < found->x + found->width && y < found->y + found->height;
}

PointerSpot confirms(const char* answer)
{
    PointerSpot spot;
    spot.confirms = true;
    spot.answer = answer;
    return spot;
}

PointerSpot PLATFORM_CALL spotAt(i32 x, i32 y)
{
    PointerSpot spot;
    heroWindow* top = topWindow();
    if (!top || !gpMouseManager)
        return spot;
    if (focusitems::isChosen(*top, x, y))
        return confirms("Return");
    const widget* found = focusitems::clicked(*top, x, y);
    // In a network game the keys belong to the chat.
    const TSingleSelectionWindow* files = dynamic_cast<const TSingleSelectionWindow*>(top);
    if (const widget* row = files && !gbRemoteOn ? focusitems::chosenRow(*top) : NULL) {
        // A saved game that is chosen is also meant from where nothing else is.
        const bool saves = files->loadGameMode || files->saveGameMode;
        // Begin does not know Return.
        if (contains(*top, row, x, y) || (saves && !(found && focusitems::takesClicks(found))))
            return confirms(saves ? "Return" : "B");
    }
    const bool isSmall = found
        && ((found->width <= kSmall && found->height <= kSmall) || dynamic_cast<const button*>(found));

    if (top == GetCurrentNormalDialog()) {
        const bool answers = found && answersMessage(found);
        spot.confirms = !answers;
        if (answers && isSmall)
            spot.target = reinterpret_cast<std::uintptr_t>(found);
        return spot;
    }
    // A building has the shape of its picture.
    if (gpTownManager && top == gpTownManager->townWindow && found
        && found->id >= 0 && found->id <= DWELLING_6_UPG_ID) {
        const bool inside = x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT;
        const i32 building = inside ? gpTownManager->townWindow->zBuffer[y * SCREEN_WIDTH + x] : 0;
        if (building)
            spot.target = placeNumber(kTownBuilding, 0, building);
        return spot;
    }
    // These too only tell something. A choice of skills keeps its button
    // disabled until one is chosen.
    spot.confirms = !isSmall
        && (dynamic_cast<const TLevelUpWindow*>(top) || dynamic_cast<const TCombatResultsWindow*>(top));
    if (isSmall && focusitems::takesClicks(found))
        spot.target = reinterpret_cast<std::uintptr_t>(found);
    else if (isMap(*top))
        spot.target = mapTarget(x, y);
    else if (isBattle(*top))
        spot.target = combatTarget(x, y);
    return spot;
}

// --- The screens ------------------------------------------------------------------

bool isTyping(const heroWindow& window)
{
    for (const widget* at = window.headWidget; at; at = at->nextWidget) {
        const textEntryWidget* text = dynamic_cast<const textEntryWidget*>(at);
        if (text && text->focus)
            return true;
    }
    return false;
}

platform::Screen PLATFORM_CALL screenNow()
{
    using platform::Screen;
    const heroWindow* top = topWindow();
    if (!top || NoFocus::any())
        return Screen::Other;
    const TSingleSelectionWindow* files = dynamic_cast<const TSingleSelectionWindow*>(top);
    if (files && files->inScenarioOptions && (files->saveGameMode || (files->loadGameMode && !gbRemoteOn)))
        return Screen::Saves;
    if (isTyping(*top))
        return Screen::Other;
    if (isMap(*top))
        return Screen::Map;
    if (isBattle(*top))
        return Screen::Battle;
    if (dynamic_cast<const TSystemOptionsWindow*>(top) || dynamic_cast<const TCombatOptionsWindow*>(top))
        return Screen::Options;
    if (dynamic_cast<const TTownScreenWindow*>(top))
        return Screen::Town;
    if (dynamic_cast<const THeroScreenWindow*>(top))
        return Screen::Hero;
    if (dynamic_cast<const TSpellbookWindow*>(top))
        return Screen::Spellbook;
    if (dynamic_cast<const TOverviewWindow*>(top))
        return Screen::Overview;
    return dynamic_cast<const TViewWorldWindow*>(top) ? Screen::WorldView : Screen::Other;
}

platform::Selected PLATFORM_CALL selectedNow()
{
    const playerData* player = gpGame ? gpGame->GetLocalPlayer() : NULL;
    if (!player)
        return platform::Selected::None;
    if (player->currTown != NO_TOWN_ID)
        return platform::Selected::Town;
    return player->currHero != eHeroNone ? platform::Selected::Hero : platform::Selected::None;
}

bool PLATFORM_CALL offersFocus()
{
    return focusitems::offered();
}

// --- The battlefield --------------------------------------------------------------

using platform::Aim;

Aim aimAt(const platform::FocusStep& step)
{
    Aim aim;
    aim.taken = step.taken;
    aim.x = step.x;
    aim.y = step.y;
    return aim;
}

Aim PLATFORM_CALL stepInBattle(i32 x, i32 y, i32 dx, i32 dy)
{
    return aimAt(focusitems::stepOnField(x, y, dx, dy));
}

Aim PLATFORM_CALL aimAttackAt(i32 x, i32 y, float dx, float dy)
{
    const heroWindow* top = topWindow();
    if (!top || !isBattle(*top) || gpCombatManager->combatCommand != SELECT_ATTACK)
        return {};
    return aimAt(focusitems::attackFrom(x, y, dx, dy));
}

// --- Scrolling --------------------------------------------------------------------

// The rows of a slider that does not know how many it shows.
const i32 kPlainRow = 24;

bool moves(const slider& bar)
{
    const i32 off = widget::WIDGET_DISABLED | widget::WIDGET_DIMMED | widget::WIDGET_DIMMED_NODRAW;
    return bar.height > bar.width && bar.numStates > 1 && (bar.status & widget::WIDGET_ACTIVE)
        && (bar.status & widget::WIDGET_DRAWN) && !(bar.status & off);
}

// The slider that moves what is at a point, or else the window's first one.
// Rows stand left of their slider, and right of one at the window's left edge,
// as in the kingdom overview. A text knows its own.
//
//     +---------------+--+--------+       +--+--------------+
//     | rows          |^ | text  ^|       |^ | rows         |
//     |               |# |       #|       |# |              |
//     |               |v |       v|       |v |              |
//     +---------------+--+--------+       +--+--------------+
slider* sliderFor(const heroWindow& window, i32 x, i32 y)
{
    x -= window.x;
    y -= window.y;
    slider* first = NULL;
    slider* beside = NULL;
    for (widget* at = window.headWidget; at; at = at->nextWidget) {
        const type_text_scroller* text = dynamic_cast<const type_text_scroller*>(at);
        slider* bar = text ? text->m_textSlider : dynamic_cast<slider*>(at);
        if (!bar || !moves(*bar))
            continue;
        if (!first)
            first = bar;
        if (text && x >= text->x && x < text->x + text->width && y >= text->y && y < text->y + text->height)
            return bar;
        const bool rowsRight = bar->x < bar->width;
        if (!text && (rowsRight ? x >= bar->x : x < bar->x + bar->width) && y >= bar->y
            && y < bar->y + bar->height)
            beside = bar;
    }
    return beside ? beside : first;
}

i32 rowHeight(const slider& bar)
{
    const i32 row = bar.pageSize > 0 ? bar.height / bar.pageSize : 0;
    return row > 0 ? row : kPlainRow;
}

i32 PLATFORM_CALL stepAt(i32 x, i32 y)
{
    const heroWindow* top = topWindow();
    if (!top || NoFocus::any() || isBattle(*top))
        return 0;
    if (isMap(*top))
        return ADV_TILE_SIZE;
    if (const TViewWorldWindow* world = dynamic_cast<const TViewWorldWindow*>(top))
        return world->TileSize();
    const slider* bar = sliderFor(*top, x, y);
    return bar ? rowHeight(*bar) : 0;
}

// Scrolling waits here for CarryOutScroll. What was meant for a window that is
// no longer on top is dropped.
struct Scroll {
    const heroWindow* window = NULL;
    i32 x = 0;
    i32 y = 0;
    i32 columns = 0;
    i32 rows = 0;
};
Scroll g_scroll;
u32 g_scrolledAt = 0;

// While the game computes or moves a hero, no loop asks. What the stick does
// then is not for later.
const i32 kStale = 300;  // milliseconds
u32 g_asked = 0;

void PLATFORM_CALL scrollAt(i32 x, i32 y, i32 columns, i32 rows)
{
    const heroWindow* top = topWindow();
    if (GameTime::ElapsedSince(g_asked) >= kStale)
        return;
    if (g_scroll.window != top)
        g_scroll = Scroll();
    g_scroll.window = top;
    g_scroll.x = x;
    g_scroll.y = y;
    g_scroll.columns += columns;
    g_scroll.rows += rows;
}

// --- The world view's scale -------------------------------------------------------

struct Scale {
    float tile;
    const char* key;
};
const Scale kScales[] = {
    { VIEW_WORLD_TILE_SCALE_FAR, "1" },
    { VIEW_WORLD_TILE_SCALE_MID, "2" },
    { VIEW_WORLD_TILE_SCALE_FULL, "4" },
};

const char* PLATFORM_CALL scaleKeyFor(i32 way)
{
    const i32 count = static_cast<i32>(std::size(kScales));
    for (i32 i = 0; i < count; ++i) {
        if (kScales[i].tile == giViewWorldScaleFloat)
            return i + way >= 0 && i + way < count ? kScales[i + way].key : nullptr;
    }
    return nullptr;
}

}

void OfferGamepad(bool offer)
{
    platform::pointerSpot = offer ? spotAt : nullptr;
    platform::screenShown = offer ? screenNow : nullptr;
    platform::selected = offer ? selectedNow : nullptr;
    platform::focusOffered = offer ? offersFocus : nullptr;
    platform::stepOnField = offer ? stepInBattle : nullptr;
    platform::aimAttack = offer ? aimAttackAt : nullptr;
    platform::scrollStep = offer ? stepAt : nullptr;
    platform::scroll = offer ? scrollAt : nullptr;
    platform::scaleKey = offer ? scaleKeyFor : nullptr;
}

void CarryOutScroll()
{
    g_asked = GameTime::Get();
    const Scroll asked = g_scroll;
    heroWindow* top = topWindow();
    if (!asked.columns && !asked.rows)
        return;
    g_scroll = Scroll();
    if (!top || top != asked.window)
        return;
    g_scrolledAt = g_asked;
    if (isMap(*top)) {
        gpAdvManager->MoveMapOrigin(gpAdvManager->map_origin.x + asked.columns,
                                    gpAdvManager->map_origin.y + asked.rows);
        gpAdvManager->ForceNewHover();
    } else if (TViewWorldWindow* world = dynamic_cast<TViewWorldWindow*>(top)) {
        world->ScrollBy(asked.columns, asked.rows);
    } else if (slider* bar = asked.rows ? sliderFor(*top, asked.x, asked.y) : NULL) {
        bar->ScrollBy(asked.rows);
    }
}

bool ScrollsByStick()
{
    const i32 kGoesOn = 200;  // milliseconds
    return platform::gamepad == platform::Gamepad::Leads && GameTime::ElapsedSince(g_scrolledAt) < kGoesOn;
}

i32 PointerPeriod()
{
    return platform::gamepad == platform::Gamepad::Leads ? platform::kGamepadPeriod : platform::kMousePeriod;
}

void LetEscapeClose(button* close)
{
    if (platform::gamepad != platform::Gamepad::None)
        close->set_hotkey(KEYCODE_ESCAPE);
}

//     +--------+           +--------+
//     | [Arno] |           | [Bree] |  the first row still in view
//     |  Bree  |   down    |  Cove  |
//     |  Cove  |   ---->   |  Dale  |
//     +--------+           +--------+
i32 RowInView(i32 chosen, i32 first, i32 visible)
{
    if (platform::gamepad != platform::Gamepad::Leads || chosen < 0)
        return chosen;
    return std::clamp(chosen, first, first + visible - 1);
}

i32 HeroStep(i32 key)
{
    return key == KEYCODE_PAGE_UP ? -1 : key == KEYCODE_PAGE_DOWN ? 1 : 0;
}

void SetWorldLevelKey(button* toLevel)
{
    toLevel->set_hotkey(KEYCODE_U);
}

bool DeletesFile(const message& msg)
{
    return msg.extra == platform::kDeleteFile;
}

bool GoesBackOnly(const message& msg)
{
    return msg.extra == platform::kBackButton;
}
