#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "quickherowindow.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "window.h"
#include "misc.h"
#include "era.h"
#include "era_none.h"
#include "era_repairs.h"
#include "era_modes.h"
#include "era_creatures.h"
#include "era_hooks.h"
#include "era_input.h"
#include "era_hero_view.h"
#include "era_ten_skills.h"
#include "era_language.h"
#include "swapmgr.h"
#include "spelldefs.h"
#include "era_health_bars.h"
#include "era_map_drag.h"
#include "era_factions.h"
#include "era_display.h"
#include "era_buttons.h"
#include "soundmgr.h"
#include "findpath.h"
#include "adventuremapwindow.h"
#include "combatwindow.h"
#include "remote.h"
#include "era_trainer.h"
#include "army.h"
#include "cmbtmgr.h"
#include "inputmgr.h"
#include "mousemgr.h"
#include "message.h"
#include "widget.h"
#include "advmgr.h"
#include "townmgr.h"
#include "era_calendar.h"
#include "bridge.h"
#include "state.h"

#include <imm.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Triggers.pas HandleImeInput. The IME can be listening while its
// composition window is hidden. Only an ongoing composition takes keys
// away from the focused widget and the game's shortcuts.
static bool s_imeOpen = true;
static bool s_composing;

static bool setImeOpen(HWND window, bool open)
{
    s_imeOpen = open;
    HIMC context = ImmGetContext(window);
    if (!context)
        return false;
    const bool wasOpen = ImmGetOpenStatus(context) != 0;
    ImmSetOpenStatus(context, open);
    ImmReleaseContext(window, context);
    return wasOpen;
}

// Heroes.pas TInputMessageQueue.AddTranslatedKeyInputMsg. Keyboard
// messages use the mouseX slot for the IsTranslated flag at 0x10.
static void queueCharacter(int code)
{
    inputManager& input = *gpInputManager;
    if (input.status == baseManager::STATUS_INACTIVE)
        return;
    message key;
    key.id = MESSAGE_KEY_DOWN;
    key.codeX = code;
    key.mouseX = true;
    input.iBuffer[input.iTail] = key;
    input.iTail = (input.iTail + 1) % inputManager::MAX_NUM_MESSAGES;
    if (input.iTail == input.iHead)
        input.iHead = (input.iHead + 1) % inputManager::MAX_NUM_MESSAGES;
}

bool windowInput(HWND window, UINT msg, WPARAM value)
{
    if (msg == WM_KILLFOCUS || (msg == WM_ACTIVATEAPP && !value)) {
        cancelMapDrag();
        healthBarFocus(false);
    } else if (msg == WM_SETFOCUS || (msg == WM_ACTIVATEAPP && value)) {
        healthBarFocus(true);
    }
    // Triggers.pas MainWndProc leaves Alt shortcuts to the scripts.
    if (msg == WM_SYSCOMMAND && value == SC_KEYMENU)
        return plugins() || installed();
    if (!gpInputManager)
        return false;
    const bool process = msg == WM_KEYDOWN && value == VK_PROCESSKEY;
    const bool ime = process || msg == WM_IME_STARTCOMPOSITION || msg == WM_IME_ENDCOMPOSITION || msg == WM_IME_CHAR;
    const bool input = (msg >= WM_KEYFIRST && msg <= WM_KEYLAST) || (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST);
    if (!ime && s_imeOpen && !input)
        return false;
    heroWindow* front = gpWindowManager ? gpWindowManager->TopWindow() : NULL;
    const bool focused = front && front->GetFocus() != NO_WIDGET_ID;
    if ((!ime && !s_composing && !focused) || (!plugins() && !installed()))
        return false;

    if (msg == WM_IME_STARTCOMPOSITION) {
        s_composing = focused;
        if (!focused)
            setImeOpen(window, false);
        return true;
    }
    if (process) {
        bool handled = focused;
        if (focused) {
            HIMC context = ImmGetContext(window);
            if (context) {
                COMPOSITIONFORM form = {0};
                form.dwStyle = CFS_FORCE_POSITION;
                form.ptCurrentPos.x = (displayWidth() - 350) / 2;
                form.ptCurrentPos.y = 150;
                ImmSetCompositionWindow(context, &form);
                ImmReleaseContext(window, context);
            }
        } else
            handled = setImeOpen(window, false) && s_composing;
        s_composing = focused;
        return handled;
    }
    if (msg == WM_IME_CHAR) {
        // AppWndProc is ANSI. Windows packs a double-byte character
        // into one message, with the first byte in the high half.
        if (value > 255)
            queueCharacter((value >> 8) & 255);
        queueCharacter(value & 255);
        return true;
    }
    if (s_composing && (msg == WM_KEYDOWN || msg == WM_KEYUP))
        return true;
    if (msg == WM_IME_ENDCOMPOSITION) {
        s_composing = false;
        return true;
    }
    if (focused)
        setImeOpen(window, true);
    return false;
}

// Track the gesture only until the button handler takes it. A canceled
// movement reminder must never rename a later shortcut or autosave.
enum EndTurnInput { NoEndTurn, EndTurnKeyDown, EndTurnClick };
static EndTurnInput s_endTurn;

bool takeEndTurnClick()
{
    bool clicked = s_endTurn == EndTurnClick;
    s_endTurn = NoEndTurn;
    return clicked;
}

static void noteEndTurn(const message& msg)
{
    if (msg.id != MESSAGE_WIDGET ||
        (msg.codeX != widget::WIDGET_SELECT && msg.codeX != widget::WIDGET_DESELECT &&
         msg.codeX != widget::WIDGET_RIGHT_SELECT))
        return;
    // button::Main waits for a mouse release and forwards just DESELECT.
    // The E hotkey forwards SELECT on key down, then DESELECT on key up.
    if (msg.codeY != TAdventureMapWindow::END_TURN_ID ||
        msg.codeX == widget::WIDGET_RIGHT_SELECT || (msg.qualifier & MESSAGE_MODIFIER_RIGHT))
        s_endTurn = NoEndTurn;
    else if (msg.codeX == widget::WIDGET_SELECT)
        s_endTurn = EndTurnKeyDown;
    else
        s_endTurn = s_endTurn == EndTurnKeyDown ? NoEndTurn : EndTurnClick;
}

void ready(bool loading)
{
    checkSpeed();
    if (!loading)
        scenarioReady(false);
    s_endTurn = NoEndTurn;
    if (loading) {
        restoreTeams();
    }
    startTrainer(true);
}

std::string dateHelp(const char* original)
{
    char text[768];
    strncpy(text, original, sizeof(text) - 1);
    text[sizeof(text) - 1] = 0;
    describing(ScreenPlace(AdventureScreen, TargetDate), true, text, sizeof(text));
    return text;
}

// gem_scripts 97 and 141 call HeroView with bQuickView. Unlike a tavern
// preview, that view refreshes the movement limit even during battle.
bool showGeneral(hero* who)
{
    if (!quickHeroScreen(who))
        return false;
    who->maxMobility = who->GetMobility();
    return true;
}

// The only identity offered for a map click is a visible hero owned by
// this player. Keep coordinates and all other objects inside the host.
static bool visiblePoint(const type_point& pos)
{
    return gpGame && gpAdvManager && gpAdvManager->map && gpCurPlayer && gpCurPlayer->IsLocalHuman() &&
           !network() && unsigned(giCurPlayer) < kNumPlayers && gpGame->GetLocalPlayerGamePos() == giCurPlayer &&
           unsigned(pos.x) < MAP_WIDTH && unsigned(pos.y) < MAP_HEIGHT && unsigned(pos.z) < gpGame->GetNumMapLevels() &&
           mapExtra && (GetMapExtra(pos) & (1 << giCurPlayer)) != 0;
}

namespace {
int catalogKey(int scan);
}

// Windows sends Alt combinations as system keys. Only claim shortcuts
// belonging to the current screen. In particular, keep the system menu
// on Alt+Space outside a local battle with group orders enabled.
bool altShortcut(unsigned key)
{
    if (!gpWindowManager || !gpWindowManager->lastActive || !gpCombatManager)
        return false;
    heroWindow* top = gpWindowManager->lastActive;
    if (top == gpCombatManager->mainWindow &&
        altButton(BattleScreen, catalogKey(MapVirtualKeyA(key, MAPVK_VK_TO_VSC)))) {
        combatManager& battle = *gpCombatManager;
        return unsigned(battle.currControl) < combatManager::NUM_SIDES && battle.IsLocalHuman[battle.currControl] &&
               (!battle.mainWindow->m_chatEdit || !battle.mainWindow->m_chatEdit->focus);
    }
    return false;
}

namespace {
enum Device { InputKeyboard, InputLeft, InputRight };
// The arrows of the backpack, and the two heroes of a meeting.
enum { LeftOne, RightOne };
enum { BackpackViewId = 8000 };

// One press or release and the place of the screen that it hits.
struct Press {
    Screen screen;
    int device, role, slot, digit;
    bool down;
    explicit Press(Screen where)
        : screen(where), device(InputKeyboard), role(TargetNone), slot(NoRow), digit(NotSet), down(false) {}
};

int digitOf(unsigned key)
{
    return key >= '0' && key <= '9' ? int(key - '0') :
           key >= VK_NUMPAD0 && key <= VK_NUMPAD9 ? int(key - VK_NUMPAD0) : NotSet;
}

int place(Press& e, int role, int slot)
{
    e.slot = slot;
    return role;
}

int adventureRole(Press& e, int id)
{
    typedef TAdventureMapWindow Map;
    switch (id) {
    // The text of the chat lies over the map and gets its clicks.
    case Map::MAP_ID:
    case Map::CHAT_TEXT_ID: return TargetMap;
    case Map::KINGDOM_OVERVIEW_ID: return TargetKingdom;
    case Map::ADVENTURE_OPTIONS_ID: return TargetAdventureOptions;
    case Map::SYSTEM_OPTIONS_ID: return TargetSystemOptions;
    case Map::NEXT_HERO_ID: return TargetNextHero;
    case Map::END_TURN_ID: return TargetEndTurn;
    case Map::QUEST_LOG_ID: return TargetQuestLog;
    // The selected hero below the lists.
    case TQuickHeroWindow::PORTRAIT_ID: return TargetPortrait;
    case TQuickHeroWindow::SPELL_POINTS_ID: return TargetMana;
    }
    if (id >= Map::HERO_MOVEMENT_0_ID && id <= Map::HERO_MOVEMENT_4_ID)
        return place(e, TargetMovementBar, id - Map::HERO_MOVEMENT_0_ID);
    if (id >= Map::HERO_MANA_0_ID && id <= Map::HERO_MANA_4_ID)
        return place(e, TargetManaBar, id - Map::HERO_MANA_0_ID);
    if (id >= Map::HERO_0_ID && id <= Map::HERO_4_ID)
        return place(e, TargetHeroPortrait, id - Map::HERO_0_ID);
    if (id >= Map::HERO_LOCATOR_0_ID && id <= Map::HERO_LOCATOR_4_ID)
        return place(e, TargetHeroLocator, id - Map::HERO_LOCATOR_0_ID);
    if (id >= Map::TOWN_0_ID && id <= Map::TOWN_4_ID)
        return place(e, TargetTownLocator, id - Map::TOWN_0_ID);
    return TargetNone;
}

int heroRole(Press& e, int id)
{
    typedef THeroScreenWindow Card;
    switch (id) {
    case Card::PORTRAIT_ID: return TargetPortrait;
    case Card::OWNER_CREST_ID: return TargetCrest;
    case Card::HERO_NAME_ID: return TargetName;
    case Card::HERO_LEVEL_CLASS_ID: return TargetClassLabel;
    case Card::ARTIFACT_SLOT_17_ID: return TargetSpellbook;
    case Card::BACKPACK_SCROLL_LEFT_ID: return place(e, TargetBackpackArrow, LeftOne);
    case Card::BACKPACK_SCROLL_RIGHT_ID: return place(e, TargetBackpackArrow, RightOne);
    case BackpackViewId: return TargetBackpackView;
    case Card::EXPERIENCE_TEXT_ID:
    case Card::EXPERIENCE_LABEL_ID: return TargetExperience;
    case Card::EXPERIENCE_ICON_ID: return TargetExperienceIcon;
    case Card::MANA_ICON_ID:
    case Card::MANA_TEXT_ID:
    case Card::MANA_LABEL_ID: return TargetMana;
    case Card::MORALE_ID: return TargetMorale;
    case Card::LUCK_ID: return TargetLuck;
    case Card::SPECIALTY_ICON_ID: return TargetSpecialty;
    case Card::SPECIALTY_LABEL_ID: return TargetSpecialtyLabel;
    case Card::QUEST_LOG_ID: return TargetQuestLog;
    }
    if (id >= Card::ARMY_SLOT_0_ID && id <= Card::ARMY_SLOT_6_ID)
        return place(e, TargetArmy, id - Card::ARMY_SLOT_0_ID);
    if (id >= Card::PRIMARY_VALUE_FIRST_ID && id <= Card::PRIMARY_SKILL_3_ID)
        return place(e, TargetPrimary, (id - Card::PRIMARY_VALUE_FIRST_ID) % kNumPrimarySkills);
    if (unsigned(id - Card::PRIMARY_NAME_FIRST_ID) < kNumPrimarySkills)
        return place(e, TargetPrimary, id - Card::PRIMARY_NAME_FIRST_ID);
    int row, part;
    if (heroWin && findSkillItem(id, row, part)) {
        const SkillCard& card = heroWin->m_visibleSkills[row];
        if (unsigned(card.skill) < kNumSecSkills && card.rank > eMasteryNone)
            return place(e, part == SkillPartPicture ? TargetSkill : TargetSkillLabel, card.skill);
    }
    if (id >= Card::ARTIFACT_SLOT_0_ID && id <= Card::ARTIFACT_SLOT_18_ID)
        return place(e, TargetArtifact, id - Card::ARTIFACT_SLOT_0_ID);
    if (unsigned(id - Card::ARTIFACT_UNDERLAY_FIRST_ID) < kNumArtifactSlots)
        return place(e, TargetArtifact, id - Card::ARTIFACT_UNDERLAY_FIRST_ID);
    if (id >= Card::BACKPACK_SLOT_0_ID && id <= Card::BACKPACK_SLOT_4_ID)
        return place(e, TargetBackpack, id - Card::BACKPACK_SLOT_0_ID);
    return id ? TargetNone : TargetBackground;
}

//   163       227
//    +---------+ 408
//    |  gold   |
//    +---------+ 433
//    |  +1000  |      the income, a part of the screen of its own
bool overIncome(int x, int y)
{
    return x >= 163 && x < 227 && y >= 408 && y < 433;
}

int townRole(Press& e, int id)
{
    typedef TTownScreenWindow City;
    switch (id) {
    case City::TOWN_NAME_ID: return TargetName;
    case City::TOWN_PORTRAIT_ID: return TargetPortrait;
    case City::HALL_ICON_ID: return TargetHall;
    case City::CASTLE_ICON_ID: return TargetFort;
    case City::INCOME_TEXT_ID: return TargetIncome;
    case City::PANORAMA_ID: case City::CREST_ID: return TargetScenery;
    }
    if (id == City::GARRISON_PORTRAIT_SELECTOR_ID)
        return TargetGarrison;
    if (id == City::VISITING_PORTRAIT_SELECTOR_ID)
        return TargetVisitor;
    if (id >= City::TOWN_GARRISON_0_SELECTOR_ID && id <= City::TOWN_GARRISON_6_SELECTOR_ID)
        return place(e, TargetGarrisonSlot, id - City::TOWN_GARRISON_0_SELECTOR_ID);
    if (id >= City::HERO_ARMY_0_SELECTOR_ID && id <= City::HERO_ARMY_6_SELECTOR_ID)
        return place(e, TargetVisitorSlot, id - City::HERO_ARMY_0_SELECTOR_ID);
    return TargetNone;
}

int roleOf(Press& e, const message& msg)
{
    const int id = msg.codeY;
    switch (e.screen) {
    case AdventureScreen: return adventureRole(e, id);
    case HeroScreen:
        return heroRole(e, id);
    case MeetingScreen:
        if (id == kSwapLeftSpellPoints || id == kSwapRolloverSpellPointsLeft)
            return place(e, TargetMana, LeftOne);
        if (id == kSwapRightSpellPoints || id == kSwapRolloverSpellPointsRight)
            return place(e, TargetMana, RightOne);
        if (unsigned(id - kSwapRolloverLeftArtifact0) < kNumArtifactSlots)
            return place(e, TargetArtifact, id - kSwapRolloverLeftArtifact0);
        if (unsigned(id - kSwapRolloverRightArtifact0) < kNumArtifactSlots)
            return place(e, TargetArtifact, id - kSwapRolloverRightArtifact0);
        break;
    case TownScreen:
        // The purse beside the number belongs to the background.
        if (id == TTownScreenWindow::TOWN_BOTTOM_ID && overIncome(msg.mouseX, msg.mouseY))
            return TargetIncome;
        return townRole(e, id);
    case BattleScreen:
        if (id == TCombatWindow::COMBAT_SURRENDER_ID)
            return TargetSurrender;
        if (id == TCombatWindow::COMBAT_CAST_SPELL_ID)
            return TargetSpellbook;
        if (gpCombatManager && (id == TCombatWindow::COMBAT_FIELD_ID || id == TCombatWindow::COMBAT_CHAT_TEXT_ID)) {
            combatManager& battle = *gpCombatManager;
            const int side = battle.lastCellIndex - combatManager::LEFT_GENERAL_GRIDINDEX;
            if (unsigned(side) < combatManager::NUM_SIDES && battle.Heroes[side])
                return place(e, TargetGeneral, side);
            if (combatManager::ValidHex(battle.lastCellIndex))
                return place(e, TargetField, battle.lastCellIndex);
        }
        break;
    default:
        break;
    }
    return TargetNone;
}

} // namespace

bool activateOption(const OptionButton& option)
{
    if (option.name.empty())
        return false;
    ScreenPlace at(OptionsScreen, TargetButton);
    at.button = option.name.c_str();
    return clicked(at, false, 0, NULL);
}

namespace {
// The place of a key in the catalog's list, which follows the scan codes
// of an American keyboard. The letters go by what the player's layout prints.
int catalogKey(int scan)
{
    const unsigned key = MapVirtualKeyA(scan, MAPVK_VSC_TO_VK) & 255;
    if (key < 'A' || key > 'Z')
        return scan <= KEYCODE_F12 ? scan : CatalogKeyNone;
    static const char rows[] = "QWERTYUIOP\0\0\0\0ASDFGHJKL\0\0\0\0\0ZXCVBNM";
    int at = 0;
    while (rows[at] != char(key))
        ++at;
    return KEYCODE_Q + at;
}

// Whose place on the screen it is: the hero or town of a row in a list,
// the one at the gate or inside, else the one the screen shows.
void findSubject(const Press& e, hero* selected, ScreenPlace& at)
{
    at.who = selected;
    if (e.screen == BattleScreen && e.role == TargetGeneral && gpCombatManager &&
        unsigned(e.slot) < combatManager::NUM_SIDES)
        at.who = gpCombatManager->Heroes[e.slot];
    const playerData* local = gpGame->GetLocalPlayer();
    if (e.screen == AdventureScreen && gpAdvManager && gpAdvManager->advWindow && local && e.slot >= 0) {
        const TAdventureMapWindow& map = *gpAdvManager->advWindow;
        if (e.role == TargetTownLocator) {
            const int id = listedTown(local, map.topTown + e.slot);
            at.where = unsigned(id) < gpGame->townPool.size() ? gpGame->GetTown(id) : NULL;
        } else if (e.role != TargetNone) {
            const int id = listedHero(local, map.topHero + e.slot);
            at.who = unsigned(id) < kNumHeroes ? gpGame->GetHero(THeroID(id)) : NULL;
        }
    }
    if ((e.screen == TownScreen || e.screen == HallScreen) && gpTownManager && gpTownManager->currTown) {
        const town& city = *gpTownManager->currTown;
        const bool inside = e.role == TargetGarrison || e.role == TargetGarrisonSlot;
        const int id = inside ? city.garrisonHero : city.occupyingHero;
        at.where = &city;
        at.who = unsigned(id) < kNumHeroes ? gpGame->GetHero(THeroID(id)) : NULL;
    }
}

// The game acts on a button when it comes up again, on all else at once.
bool actsOnRelease(int role)
{
    switch (role) {
    case TargetButton: case TargetKingdom: case TargetAdventureOptions: case TargetSystemOptions:
    case TargetNextHero: case TargetEndTurn: case TargetBackpackArrow: case TargetSurrender:
    case TargetQuestLog: return true;
    default: return false;
    }
}

// A rule asked for the list of saved games. The map leaves for it only
// after the rule is done.
bool s_loadAsked;

bool offerInput(const Press& e, const message& msg, hero* selected, const type_point* pointer,
                const std::string& button)
{
    if (!gpGame)
        return false;
    ScreenPlace at(e.screen, e.role, e.slot);
    findSubject(e, selected, at);
    int modifiers = msg.qualifier;
    if (e.device == InputKeyboard) {
        const int key = catalogKey(msg.codeX & 255);
        const char* pressed = e.down && (modifiers & MESSAGE_MODIFIER_ALT) ? altButton(Screen(e.screen), key) : NULL;
        if (!pressed)
            return e.down && keyPressed(at, key, modifiers);
        at.item = TargetButton;
        at.slot = NoRow;
        at.button = pressed;
        return clicked(at, false, modifiers, NULL);
    }
    if (gpInputManager)
        modifiers |= gpInputManager->GetCurrQuals();
    at.button = button.c_str();
    const bool right = e.device == InputRight;
    if (e.role == TargetNone || (e.down != 0) == (!right && actsOnRelease(e.role)))
        return false;
    const bool map = e.screen == AdventureScreen && e.role == TargetMap && pointer && visiblePoint(*pointer);
    if (!clicked(at, right, modifiers, map ? pointer : NULL))
        return false;
    // Whatever the rule did there may change the way and the line below.
    if (map && gpAdvManager && gpAdvManager->advWindow) {
        gpAdvManager->advWindow->UpdateHeroLocators(KEEP_LOCATOR_TOP, true, true);
        gpAdvManager->ForceNewHover();
        gpAdvManager->Reseed(0, 0);
    }
    if (e.screen == TownScreen && gpTownManager && gpTownManager->currTown)
        gpTownManager->RedrawTownScreen();
    return true;
}
}

// The tools of a developer come after every rule.
static bool developerInput(const Press& e, const message& msg, const type_point* pointer)
{
    if (!e.down)
        return false;
    if (e.device == InputKeyboard)
        return developerKey(e.screen, catalogKey(msg.codeX & 255), msg.qualifier, pointer);
    return e.screen == AdventureScreen && e.device == InputLeft && (msg.qualifier & MESSAGE_MODIFIER_ALT) &&
           !(msg.qualifier & (MESSAGE_MODIFIER_CONTROL_KEYS | MESSAGE_MODIFIER_SHIFT_KEYS)) &&
           developerClick(e.role, e.slot, pointer);
}

static bool describeItem(Screen screen, int id, hero* selected, bool popup, char* text, unsigned size)
{
    if (!handles(onDescribing) || !gpGame)
        return false;
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    Press e(screen);
    e.role = roleOf(e, msg);
    if (e.role == TargetNone)
        return false;
    ScreenPlace at(screen, e.role, e.slot);
    findSubject(e, selected, at);
    return describing(at, popup, text, size);
}

void itemHint(Screen screen, int id, hero* selected, char* text, unsigned size)
{
    describeItem(screen, id, selected, false, text, size);
}

std::string growthHint(const town& where, int slot, const std::string& text)
{
    char shown[768];
    // A longer text would lose its end.
    if (text.size() >= sizeof(shown))
        return text;
    strcpy(shown, text.c_str());
    ScreenPlace at(TownScreen, TargetGrowth, slot);
    at.where = &where;
    return describing(at, true, shown, sizeof(shown)) ? std::string(shown) : text;
}

std::string bookText(const hero& who, int spell, bool popup, const std::string& text)
{
    char shown[768];
    if (text.size() >= sizeof(shown))
        return text;
    strcpy(shown, text.c_str());
    ScreenPlace at(SpellbookScreen, TargetSpell);
    at.who = &who;
    at.id = spell;
    return describing(at, popup, shown, sizeof(shown)) ? std::string(shown) : text;
}

bool itemPopup(Screen screen, int id, hero* selected)
{
    char text[768] = "";
    if (!describeItem(screen, id, selected, true, text, sizeof(text)) || !*text)
        return false;
    NormalDialog(text, NORMAL_DIALOG_POPUP);
    return true;
}

bool buildingClicked(town& city, int building, bool right)
{
    if (unsigned(building) >= MAX_BUILDING_TYPE)
        return false;
    ScreenPlace at(TownScreen, TargetBuilding, building);
    at.where = &city;
    at.who = unsigned(city.occupyingHero) < kNumHeroes ? gpGame->GetHero(THeroID(city.occupyingHero)) : NULL;
    return clicked(at, right, gpInputManager ? gpInputManager->GetCurrQuals() : 0, NULL);
}

bool meetingSkill(const hero& who, int skill, bool right)
{
    ScreenPlace at(MeetingScreen, TargetSkill, skill);
    at.who = &who;
    return clicked(at, right, gpInputManager ? gpInputManager->GetCurrQuals() : 0, NULL);
}

bool heldKey(int key)
{
    static const char rows[] = "QWERTYUIOP\0\0\0\0ASDFGHJKL\0\0\0\0\0ZXCVBNM";
    const unsigned at = key - KEYCODE_Q;
    // A letter is looked for by what the player's layout prints.
    int code = at < sizeof(rows) && rows[at] ? int(rows[at]) : int(MapVirtualKeyA(key, MAPVK_VSC_TO_VK));
    // The scan code of Control is that of the left one.
    if (code == VK_CONTROL)
        code = VK_LCONTROL;
    return code && (GetKeyState(code) & KEY_IS_DOWN) != 0;
}

bool altKeyPressed(const message& msg)
{
    return msg.id == MESSAGE_KEY_DOWN && (msg.qualifier & MESSAGE_MODIFIER_ALT) && gpCombatManager && gpWindowManager &&
           gpCombatManager->mainWindow && gpWindowManager->lastActive == gpCombatManager->mainWindow &&
           unsigned(gpCombatManager->currControl) < combatManager::NUM_SIDES &&
           altButton(BattleScreen, catalogKey(msg.codeX & 255)) &&
           screenInput(BattleScreen, msg, gpCombatManager->Heroes[gpCombatManager->currControl]);
}

bool askLoad()
{
    if (network() || !gpWindowManager || !gpAdvManager || gpWindowManager->lastActive != gpAdvManager->advWindow)
        return false;
    return s_loadAsked = true;
}

int distanceTo(const hero& who, const type_point& at)
{
    if (!visiblePoint(at) || who.playerOwner != giCurPlayer || &who != gpGame->GetCurrHero() || !gpSearchArray)
        return NoWay;
    gpAdvManager->SeedTo(at);
    const pathCell* goal = gpSearchArray->get_cell(at, false);
    return goal && goal->visited ? goal->cost : NoWay;
}

bool screenInput(Screen screen, const message& msg, hero* selected, const type_point* pointer, bool* quickLoad)
{
    if (screen == AdventureScreen)
        noteEndTurn(msg);
    Press e(screen);
    // A rule may move the map while it runs.
    const type_point position = pointer ? *pointer : type_point(NotSet, NotSet, NotSet);
    if (pointer)
        pointer = &position;
    ButtonOwner owner;
    if (msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP) {
        e.down = msg.id == MESSAGE_KEY_DOWN;
        e.digit = digitOf(MapVirtualKeyA(msg.codeX & 255, MAPVK_VSC_TO_VK) & 255);
    } else if (msg.id == MESSAGE_WIDGET && (msg.codeX == widget::WIDGET_SELECT ||
               msg.codeX == widget::WIDGET_RIGHT_SELECT || msg.codeX == widget::WIDGET_DESELECT)) {
        e.down = msg.codeX != widget::WIDGET_DESELECT;
        e.device = (msg.qualifier & MESSAGE_MODIFIER_RIGHT) ||
                   msg.codeX == widget::WIDGET_RIGHT_SELECT ? InputRight : InputLeft;
        if (addedButton(msg.codeY)) {
            if (!buttonOwner(screen, msg.codeY, owner))
                return false;
            e.role = TargetButton;
        } else {
            e.role = roleOf(e, msg);
        }
    } else
        return false;
    s_loadAsked = false;
    if (offerInput(e, msg, selected, pointer, owner.name)) {
        if (s_loadAsked && quickLoad)
            *quickLoad = true;
        return true;
    }
    if (screen == BattleScreen && gpCombatManager && e.down && e.digit > 0 &&
        !(msg.qualifier & (MESSAGE_MODIFIER_CONTROL_KEYS | MESSAGE_MODIFIER_ALT)) &&
        switchMode(*gpCombatManager, e.digit))
        return true;
    if (developerInput(e, msg, pointer))
        return true;
    // Nobody took a right click on the button of a rule.
    return e.device == InputRight && e.down && e.role == TargetButton && addedHelp(screen, msg.codeY);
}
} // namespace Era
