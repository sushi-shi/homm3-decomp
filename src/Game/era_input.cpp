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
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "window.h"
#include "misc.h"
#include "era.h"
#include "era_repairs.h"
#include "era_festival.h"
#include "era_town_menu.h"
#include "era_enhancement.h"
#include "era_difficulty.h"
#include "era_career.h"
#include "era_modes.h"
#include "era_creatures.h"
#include "era_hooks.h"
#include "era_rules.h"
#include "era_input.h"
#include "era_hero_view.h"
#include "era_actor.h"
#include "era_dialog.h"
#include "era_language.h"
#include "swapmgr.h"
#include "spelldefs.h"
#include "era_health_bars.h"
#include "era_map_drag.h"
#include "era_factions.h"
#include "era_display.h"
#include "era_buttons.h"
#include "era_commanders.h"
#include "era_achievements.h"
#include "soundmgr.h"
#include "era_ranks.h"
#include "findpath.h"
#include "adventuremapwindow.h"
#include "combatwindow.h"
#include "remote.h"
#include "era_editor.h"
#include "era_trainer.h"
#include "era_options.h"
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
    key.mouseX = 1;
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

static void notice(const char* line, int picture = -1, int item = 0, bool popup = false)
{
    if (line[0])
        NormalDialog(line, popup ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT, -1, -1, picture, item,
                     -1, 0, -1, 0, -1, 0);
}

void ready(bool loading)
{
    checkSpeed();
    festivalDay(loading,true);
    s_endTurn = NoEndTurn;
    if (loading) {
        loadOptions();
        restoreTeams();
    }
    startTrainer(false,false);
    if (!handles(onWorldReady))
        return;
    WorldReady e = {0};
    WorldReadyResult r = {{0}};
    e.loading = loading;
    e.generated = generatedMap();
    e.campaign = gbInCampaign;
    strncpy(e.name, gpGame->sMapHeader.Name.c_str(), sizeof(e.name) - 1);
    e.width = e.height = gpGame->sMapHeader.Size;
    e.levels = gpGame->sMapHeader.HasTwoLayers ? 2 : 1;
    e.day = gpGame->get_current_turn();
    e.difficulty = gpGame->sSetup.difficulty;
    for (int i = 0; i < kNumPlayers; ++i) {
        e.players[i].occupied = !gpGame->playerDead[i];
        e.players[i].human = gpGame->player[i].IsHuman();
        e.players[i].color = i;
    }
    if (emit(e, r)) {
        startTrainer(r.trainer!=0,r.coordinates!=0);
        notice(r.notice);
    }
}

static bool panel(ScreenHint& e)
{
    const std::string text = screenHint(e);
    if (text.empty())
        return false;
    NormalDialog(text.c_str(),NORMAL_DIALOG_POPUP);
    return true;
}

std::string dateHelp(const char* original)
{
    if (!handles(onScreenHint))
        return original;
    SYSTEMTIME time;
    SYSTEM_POWER_STATUS power;
    GetLocalTime(&time);
    ScreenHint e={HintDate};
    e.player=giCurPlayer;
    e.hour=time.wHour;
    e.minute=time.wMinute;
    e.second=time.wSecond;
    e.battery=GetSystemPowerStatus(&power) && power.BatteryLifePercent<=100 &&
              !(power.BatteryFlag&128) ? power.BatteryLifePercent : -1;
    const std::string extra = screenHint(e);
    return extra.empty() ? std::string(original) : std::string(original) + "\n\n" + extra;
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

static hero* mapTarget(const type_point& pos)
{
    if (!visiblePoint(pos))
        return NULL;
    const NewmapCell* cell = gpAdvManager->GetCell(pos);
    if (!cell || cell->type != HERO || !cell->is_trigger)
        return NULL;
    for (int i = 0; i < gpCurPlayer->numHeroes; ++i) {
        const THeroID id = gpCurPlayer->heroes[i];
        if (unsigned(id) >= kNumHeroes || id != cell->extraInfo)
            continue;
        hero* target = gpGame->GetHero(id);
        if (target && target->playerOwner == giCurPlayer && target->get_location() == pos)
            return target;
    }
    return NULL;
}

static bool route(hero* active, const type_point& pos)
{
    if (!visiblePoint(pos) || !active || active->playerOwner != giCurPlayer || !gpSearchArray)
        return false;
    gpAdvManager->SeedTo(pos);
    const pathCell* dest = gpSearchArray->get_cell(pos, false);
    ScreenHint hint = {HintRoute};
    hint.player = giCurPlayer;
    strncpy(hint.name, active->name, sizeof(hint.name) - 1);
    hint.cost = dest && dest->visited ? dest->cost : -1;
    hint.available = active->currMobility;
    return panel(hint);
}

static bool selectMapHero(const ScreenCommand& e, const type_point& pos, bool dismiss)
{
    hero* target = mapTarget(pos);
    if (!target || target->id != e.mapHero || target->id == e.hero ||
        target == gpGame->GetCurrHero() || !gpAdvManager->advWindow)
        return false;
    if (dismiss) {
        target->Deallocate(true, false);
        gpAdvManager->Reseed(0, 0);
        gpAdvManager->UpdateRadar(true, true, false, false, false);
        gpAdvManager->advWindow->UpdateHeroLocators(-1, true, true);
        gpAdvManager->RedrawAdvScreen(true, true);
    } else {
        gpAdvManager->SetHeroContext(THeroID(e.mapHero), 0, false, true);
    }
    return true;
}

bool cancelWalk(const army& stack,int goal)
{
    return setting(World::SettingKeepIdleWalk) && stack.Is(creatureDoubleWide) && goal==stack.gridIndex;
}

// Use the same payer as ProcessNextAction. In hot seat the battle's
// controlling side can differ from the current adventure player.
static bool surrenderPanel(combatManager& battle)
{
    const int side=battle.currControl;
    if (unsigned(side)>=2 || !battle.IsLocalHuman[side] || !battle.Heroes[side] ||
        unsigned(battle.iPlayer[side])>=kNumPlayers || unsigned(battle.iPlayer[1-side])>=kNumPlayers ||
        !battle.Heroes[1-side] || (battle.combatTown && side==COMBAT_DEFENDER) || randomLeader())
        return false;
    const widget* button=battle.mainWindow ? battle.mainWindow->GetWidget(TCombatWindow::COMBAT_SURRENDER_ID) : NULL;
    if (button && (button->status & widget::WIDGET_DIMMED))
        return false;
    ScreenHint e={HintSurrender};
    e.screen=BattleScreen;
    e.player=battle.iPlayer[side];
    e.available=gpGame->player[battle.iPlayer[side]].resources[GOLD];
    e.cost=battle.get_surrender_cost();
    return panel(e);
}

// Windows sends Alt combinations as system keys. Only claim shortcuts
// belonging to the current screen. In particular, keep the system menu
// on Alt+Space outside a local battle with group orders enabled.
bool altShortcut(unsigned key)
{
    if (!gpWindowManager || !gpWindowManager->lastActive || !handles(onScreenCommand))
        return false;
    heroWindow* top = gpWindowManager->lastActive;
    if (gpAdvManager && top == gpAdvManager->advWindow)
        return gpCurPlayer && gpCurPlayer->IsLocalHuman() && gpAdvManager->advWindow->chatEdit &&
               !gpAdvManager->advWindow->chatEdit->focus && trainerShortcut(key);
    if (gpCombatManager && top == gpCombatManager->mainWindow &&
        (key == 'W' || key == 'D' || key == VK_SPACE) && handles(onGroupOrder)) {
        combatManager& battle = *gpCombatManager;
        return unsigned(battle.currControl) < 2 && battle.IsLocalHuman[battle.currControl] &&
               (!battle.mainWindow->m_chatEdit || !battle.mainWindow->m_chatEdit->focus);
    }
    return false;
}

// The command adapter owns scan codes, widget IDs and hit testing. The same
// physical keys reach scripts as logical keys on every game surface.
void screenKey(ScreenCommand& e, unsigned key)
{
    enum { Tilde = 0xc0 };
    e.digit = -1;
    e.townShortcut = false;
    if (e.screen == TownScreen && key) {
        const char* configured = findModText("gem_settings.town_menu.dlg_run_bttn");
        int shortcut = Tilde;
        e.townShortcut = (!configured || parseModNumber(configured, shortcut)) && int(key) == shortcut;
    }
    if (key >= 'A' && key <= 'Z')
        e.key = PressA + key - 'A';
    else if (key >= VK_F1 && key <= VK_F12)
        e.key = PressF1 + key - VK_F1;
    else if (key >= '0' && key <= '9') {
        e.key = PressDigit;
        e.digit = key - '0';
    } else if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) {
        e.key = PressDigit;
        e.digit = key - VK_NUMPAD0;
    } else {
        switch (key) {
        case VK_SPACE: e.key = PressSpace; break;
        case Tilde: e.key = PressTilde; break;
        case VK_PRIOR: e.key = PressPageUp; break;
        case VK_NEXT: e.key = PressPageDown; break;
        default: e.key = PressOther;
        }
    }
}

void screenModifiers(ScreenCommand& e, int modifiers)
{
    // The widget replaces the qualifiers on a right press. ERA reads
    // held keys independently (9999 era - stdlib.erm, lines 94-124).
    if (e.device == InputRight && gpInputManager)
        modifiers |= gpInputManager->GetCurrQuals();
    e.shift = (modifiers & MESSAGE_MODIFIER_SHIFT_KEYS) != 0;
    e.ctrl = (modifiers & MESSAGE_MODIFIER_CONTROL_KEYS) != 0;
    e.leftCtrl = e.ctrl && (GetKeyState(VK_LCONTROL) & 0x8000) != 0;
    e.alt = (modifiers & MESSAGE_MODIFIER_ALT) != 0;
}

namespace {
int place(ScreenCommand& e, int role, int slot)
{
    e.slot = slot;
    return role;
}

int adventureRole(ScreenCommand& e, int id)
{
    typedef TAdventureMapWindow Map;
    switch (id) {
    case Map::MAP_ID: return TargetMap;
    case Map::KINGDOM_OVERVIEW_ID: return TargetKingdom;
    case Map::ADVENTURE_OPTIONS_ID: return TargetAdventureOptions;
    case Map::SYSTEM_OPTIONS_ID: return TargetSystemOptions;
    case Map::NEXT_HERO_ID: return TargetNextHero;
    case Map::END_TURN_ID: return TargetEndTurn;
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

int heroRole(ScreenCommand& e, int id)
{
    typedef THeroScreenWindow Card;
    switch (id) {
    case Card::PORTRAIT_ID: return TargetPortrait;
    case Card::HERO_NAME_ID: return TargetName;
    case Card::HERO_LEVEL_CLASS_ID: return TargetClassLabel;
    case Card::ARTIFACT_SLOT_17_ID: return TargetSpellbook;
    case Card::BACKPACK_SCROLL_LEFT_ID: return place(e, TargetBackpackArrow, 0);
    case Card::BACKPACK_SCROLL_RIGHT_ID: return place(e, TargetBackpackArrow, 1);
    case 8000: return TargetBackpackView;
    case Card::EXPERIENCE_TEXT_ID:
    case Card::EXPERIENCE_LABEL_ID: return TargetExperience;
    case Card::EXPERIENCE_ICON_ID: return TargetExperienceIcon;
    case Card::MANA_ICON_ID:
    case Card::MANA_TEXT_ID:
    case Card::MANA_LABEL_ID: return TargetMana;
    case Card::MORALE_ID: return TargetMorale;
    case Card::LUCK_ID: return TargetLuck;
    case Card::SPECIALTY_ICON_ID: return TargetSpecialty;
    case Card::QUEST_LOG_ID: return TargetQuestLog;
    }
    if (id >= Card::ARMY_SLOT_0_ID && id <= Card::ARMY_SLOT_6_ID)
        return place(e, TargetArmy, id - Card::ARMY_SLOT_0_ID);
    if (id >= Card::PRIMARY_VALUE_FIRST_ID && id <= Card::PRIMARY_SKILL_3_ID)
        return place(e, TargetPrimary, (id - Card::PRIMARY_VALUE_FIRST_ID) % kNumPrimarySkills);
    if (unsigned(id - Card::PRIMARY_NAME_FIRST_ID) < kNumPrimarySkills)
        return place(e, TargetPrimary, id - Card::PRIMARY_NAME_FIRST_ID);
    if (id >= Card::ARTIFACT_SLOT_0_ID && id <= Card::ARTIFACT_SLOT_18_ID)
        return place(e, TargetArtifact, id - Card::ARTIFACT_SLOT_0_ID);
    if (unsigned(id - Card::ARTIFACT_UNDERLAY_FIRST_ID) < kNumArtifactSlots)
        return place(e, TargetArtifact, id - Card::ARTIFACT_UNDERLAY_FIRST_ID);
    if (id >= Card::BACKPACK_SLOT_0_ID && id <= Card::BACKPACK_SLOT_4_ID)
        return place(e, TargetBackpack, id - Card::BACKPACK_SLOT_0_ID);
    return TargetNone;
}

int townRole(ScreenCommand& e, int id)
{
    typedef TTownScreenWindow City;
    if (id == City::TOWN_NAME_ID)
        return TargetName;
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

int roleOf(ScreenCommand& e, const message& msg)
{
    const int id = msg.codeY;
    switch (e.screen) {
    case AdventureScreen: return adventureRole(e, id);
    case HeroScreen:
        // The entire skills rectangle accepts a click, even between cards.
        e.skillsArea = msg.mouseX >= 77 && msg.mouseX <= 362 && msg.mouseY >= 283 && msg.mouseY <= 470;
        return heroRole(e, id);
    case MeetingScreen:
        if (id == kSwapLeftSpellPoints || id == kSwapRolloverSpellPointsLeft)
            return place(e, TargetMana, 0);
        if (id == kSwapRightSpellPoints || id == kSwapRolloverSpellPointsRight)
            return place(e, TargetMana, 1);
        break;
    case TownScreen: return townRole(e, id);
    case BattleScreen:
        if (id == TCombatWindow::COMBAT_SURRENDER_ID)
            return TargetSurrender;
        if (gpCombatManager && e.device == InputRight && (id == 0 || id == 1)) {
            combatManager& battle = *gpCombatManager;
            const int side = battle.lastCellIndex - combatManager::LEFT_GENERAL_GRIDINDEX;
            if (unsigned(side) < 2 && battle.Heroes[side]) {
                e.friendly = battle.iPlayer[side] == gpGame->GetLocalPlayerGamePos();
                return place(e, TargetGeneral, side);
            }
        }
        break;
    }
    return TargetNone;
}

struct Gesture {
    int widgetId;
    hero* selected;
    type_point position;
    const type_point* pointer;
    bool* quickLoad;
    ButtonOwner owner;
    Gesture(int id, hero* selected, const type_point* pointer, bool* quickLoad)
        : widgetId(id), selected(selected), position(pointer ? *pointer : type_point(-1, -1, -1)),
          pointer(pointer ? &position : NULL), quickLoad(quickLoad) {}
};

bool validNotice(const ScreenCommandResult& r, bool inspect)
{
    if (inspect)
        return r.notice[0] && !r.popup && !r.allowNative && r.picture == -1 && !r.item;
    if (r.action != RequestNotice)
        return !r.notice[0] && !r.popup && !r.allowNative && r.picture == -1 && !r.item;
    if (!r.notice[0] || (r.popup && r.allowNative))
        return false;
    switch (r.picture) {
    case -1: return !r.item;
    case RES_ARTIFACT: return unsigned(r.item) < kNumArtifactTypes;
    case RES_SPELL: return unsigned(r.item) < kNumSpells;
    case RES_SECONDARY_SKILL: return r.item >= 3 && r.item < 3 + 3 * kNumSecSkills;
    case RES_BAD_LUCK:
    case RES_PRIMARY_SKILL_POWER:
    case RES_PRIMARY_SKILL_KNOWLEDGE: return !r.item;
    case RES_BAD_MORALE: return unsigned(r.item) <= 1;
    default: return false;
    }
}

// One command has one operand. A malformed contribution must not suppress
// the next listener or change even the listener's own click sequence.
bool coherent(const ScreenCommand& e, const ScreenCommandResult& r, bool subject)
{
    const bool inspect = subject && r.action == RequestInspect &&
                         (e.role == TargetEnemyHero || e.role == TargetGuild);
    if (inspect) {
        if (r.inspect.mana > e.sight.mana ||
            (e.role == TargetGuild ? r.inspect.levels <= e.sight.guild : r.inspect.levels || r.inspect.movement))
            return false;
    } else if (r.inspect.mana || r.inspect.levels || r.inspect.movement) {
        return false;
    }
    return (r.action == RequestPanel) == (r.panel != OpenNone) &&
           (r.action == RequestNavigate) == (r.move != NavigateNone) &&
           (r.action == RequestMode) == (r.mode != SwitchToNone) &&
           (r.action == RequestOrder) == (r.order != OrderAllNone) &&
           (r.action == RequestEdit || r.action == RequestTrainer) == (r.entry != EditClose) &&
           (r.action == RequestEdit || r.action == RequestTrainer || r.action == RequestCareer || !r.selection) &&
           (r.action == RequestUpgrade || (r.action == RequestPrompt) == (r.prompt.kind != PromptNone)) &&
           validPrompt(r.prompt) &&
           validNotice(r, inspect);
}

bool validEditor(const ScreenCommand& e, const ScreenCommandResult& r, const Gesture& input)
{
    if (r.action == RequestTrainer) {
        if (e.screen == BattleScreen)
            return e.localSide && r.selection == -1 && (r.entry == EditBattle || (r.entry == EditTerrain && !e.people));
        if (e.screen != AdventureScreen)
            return false;
        switch (r.entry) {
        case EditMap:
            return e.scanner && input.pointer && input.pointer->is_valid() &&
                   unsigned(input.pointer->z) < gpGame->GetNumMapLevels();
        case EditChooseTool: return e.scanner && r.selection >= 0;
        case EditRoster:
        case EditSelectHero:
        case EditTools:
        case EditScanner: return r.selection == -1;
        default: return false;
        }
    }
    if (e.screen == AdventureScreen) {
        switch (r.entry) {
        case EditHero:
            if (r.selection == -1)
                return input.pointer != NULL;
            // fall through
        case EditTown: return unsigned(r.selection) < 5 && gpAdvManager && gpAdvManager->advWindow;
        case EditToggle:
        case EditReveal:
        case EditHide: return r.selection == 0;
        default: return false;
        }
    }
    if (e.screen != HeroScreen || !input.selected)
        return false;
    switch (r.entry) {
    case EditPrimary: return unsigned(r.selection) < kNumPrimarySkills;
    case EditSlot: return unsigned(r.selection) < 7;
    case EditSpells:
    case EditGear:
    case EditLuck:
    case EditMorale:
    case EditMana:
    case EditExperience:
    case EditSkills: return r.selection == -1;
    default: return false;
    }
}

bool editor(const ScreenCommand& e, const ScreenCommandResult& r, const Gesture& input)
{
    if (network() || cheatsDisabled() || !gpCurPlayer || (!e.localSide && !gpCurPlayer->IsLocalHuman()))
        return false;
    const bool applied = r.action == RequestTrainer ?
        train(input.pointer, r.entry, r.selection) : edit(input.selected, input.pointer, r.entry, r.selection);
    if (!applied)
        return false;
    if (e.screen == AdventureScreen && gpAdvManager) {
        gpAdvManager->ForceNewHover();
        gpAdvManager->RedrawAdvScreen(true, true);
    }
    // UN:R3 at the end of the menu in the window of a hero.
    if (e.screen == HeroScreen && heroWin) {
        heroWin->SetupHeroView();
        heroWin->DrawWindow(true, 0, 32767);
    }
    return true;
}

bool commander(hero* selected, bool right)
{
    if (!selected || !heroWin)
        return false;
    if (right || holding_artifact.type == eArtifactNone)
        commanderPanel(selected, right);
    else if (gpMouseManager && giveCommander(selected, holding_artifact.type)) {
        holding_artifact.type = eArtifactNone;
        gpMouseManager->SetPointer(mouseManager::DEFAULT_ARROW_POINTER, mouseManager::DEFAULT_SET);
    }
    if (heroWin) {
        heroWin->SetupHeroView();
        heroWin->DrawWindow(true, 0, 32767);
    }
    return true;
}

bool openPanel(const ScreenCommand& e, const ScreenCommandResult& r, const Gesture& input)
{
    switch (r.panel) {
    case OpenDifficulty: return difficultyMenu();
    case OpenWeek: return weekPopup();
    case OpenCommander: return commander(input.selected, e.device == InputRight);
    case OpenAchievements:
        if (!input.selected)
            return false;
        achievements(input.selected);
        return true;
    case OpenPeons: {
        if (!gpTownManager || !gpTownManager->currTown)
            return false;
        town& city = *gpTownManager->currTown;
        const int townNumber = city.id;
        if (!workers(city))
            return true;
        if (gpTownManager && gpTownManager->currTown == &city && city.id == townNumber)
            gpTownManager->RedrawTownScreen();
        return true;
    }
    default: return false;
    }
}

bool request(const Listener& who, const ScreenCommand& e, const ScreenCommandResult& r, const Gesture& input)
{
    hero* selected = input.selected;
    switch (r.action) {
    case RequestConsume: return true;
    case RequestNotice: {
        heroWindow* previous = gpWindowManager ? gpWindowManager->lastActive : NULL;
        notice(r.notice, r.picture, r.item, r.popup);
        // End Turn also displays native help, so long as its window is still active.
        return !r.allowNative || !activeListener(who) || !gpWindowManager ||
               gpWindowManager->lastActive != previous || giCurPlayer != e.player;
    }
    case RequestPanel: return openPanel(e, r, input);
    case RequestEdit:
    case RequestTrainer: return editor(e, r, input);
    case RequestCareer:
        return selected && (e.screen == HeroScreen || e.screen == MeetingScreen) && r.selection >= 0 &&
               careerInfo(selected, r.selection, e.device == InputRight);
    case RequestBanner:
        // GEM 268 asks for left Ctrl. With only right Ctrl, let rankControl
        // handle WoG 240's single banner.
        if (e.screen == HeroScreen && e.leftCtrl && e.role == TargetArmy && unsigned(e.slot) < 7 &&
            selected && selected->playerOwner == giCurPlayer && heroWin && !heroWin->m_tavernPreview &&
            takeBanner(selected, e.slot)) {
            launch_sample("Button.wav");
            heroWin->SetupHeroView();
            heroWin->DrawWindow(true, 0, 32767);
            return true;
        }
        break;
    case RequestUpgrade:
        if (gpTownManager && gpTownManager->currTown && upgradeUnits(*gpTownManager->currTown, who, e, r)) {
            if (gpTownManager && gpTownManager->currTown && gpTownManager->currTown->id == e.upgrades.town) {
                gpTownManager->ResetStrips();
                gpTownManager->RedrawTownScreen();
            }
            return true;
        }
        break;
    case RequestMode: return e.localSide && switchMode(*gpCombatManager, r.mode);
    case RequestOrder: return e.localSide && orderAll(*gpCombatManager, r.order == OrderAllWait);
    case RequestSurrender: return e.localSide && surrenderPanel(*gpCombatManager);
    case RequestInspect:
        if (e.screen == AdventureScreen && e.role == TargetMap && e.hero >= 0 && e.hero == e.mapHero &&
            input.pointer && selected && mapTarget(*input.pointer) == selected)
            return showGeneral(selected);
        return e.screen == BattleScreen && e.role == TargetGeneral && unsigned(e.slot) < 2 &&
               gpCombatManager && gpCombatManager->Heroes[e.slot] && showGeneral(gpCombatManager->Heroes[e.slot]);
    case RequestNavigate:
        if (e.screen != AdventureScreen || e.role != TargetMap || !e.down || !input.pointer)
            return false;
        if (r.move == NavigateRoute)
            return route(selected, *input.pointer);
        if (r.move == NavigateSelectHero)
            return selectMapHero(e, *input.pointer, false);
        break;
    case RequestLoad:
        if (e.screen != AdventureScreen || !gpCurPlayer || !gpCurPlayer->IsLocalHuman())
            return false;
        if (input.quickLoad && !network()) {
            *input.quickLoad = true;
            return true;
        }
        break;
    }
    return false;
}

// These orders belong to the hero shown in the front window, which can
// differ from the selected hero on the adventure map. Only the module
// owning the saved detachment receives its count and standing order.
bool followerControl(const Listener& listener, const ScreenCommand& e)
{
    return e.screen == HeroScreen && e.device == InputLeft && unsigned(e.hero) < kNumHeroes &&
           (e.role == TargetPortrait || e.role == TargetButton) && provides(listener, "followers");
}

Followers followers(const Listener& listener, const ScreenCommand& e)
{
    Followers view = {0};
    if (!gpGame || !followerControl(listener, e))
        return view;
    const hero* h = gpGame->GetHero(THeroID(e.hero));
    if (!h || h->id != e.hero)
        return view;
    view.count = read(AssassinsHired, e.hero);
    view.idle = read(AssassinsIdle, e.hero) != 0;
    view.own = h->playerOwner == e.player && (!heroWin || (!heroWin->m_tavernPreview && !heroWin->m_quickView));
    view.held = holding_artifact.type != eArtifactNone;
    view.button = hasControl(HeroScreen, listener.module, NULL);
    return view;
}

// The hosts of these windows supply their own live targets. A stale
// control cannot switch to an unrelated action in the same dispatch.
bool subjectAction(const ScreenCommand& e, int action)
{
    if (action == RequestNone || action == RequestConsume)
        return true;
    if (e.screen == BattleMarginScreen && e.role == TargetMarkedSpell) {
        if (!e.localSide || unsigned(e.slot) >= 10)
            return false;
        switch (action) {
        case RequestAssign:
        case RequestClear: return e.device == InputLeft && !e.down;
        case RequestInspect: return e.device == InputRight && e.down;
        case RequestCast:
            return e.device == InputKeyboard && e.down && e.key == PressDigit &&
                   e.digit == (e.slot + 1) % 10;
        default: return false;
        }
    }
    if (e.screen == TownScreen && e.role == TargetGuild && action == RequestStudy)
        return e.device == InputLeft && !e.down && e.localSide;
    if (e.screen == GuildScreen && e.role == TargetGuildSpell) {
        if (!e.down || unsigned(e.slot) >= 30)
            return false;
        if (action == RequestResearch)
            return e.device == InputLeft && !e.covered;
        return action == RequestInspect && (e.device == InputRight || (e.device == InputLeft && e.covered));
    }
    return action == RequestInspect && e.device == InputRight && e.down &&
           ((e.screen == TownScreen && e.role == TargetGuild) ||
            (e.screen == AdventureScreen && e.role == TargetEnemyHero));
}

// Check that the screen can act on this command before it preempts another listener.
bool offeredHere(const ScreenCommand& e, const ScreenCommandResult& r, const Gesture& input)
{
    switch (r.action) {
    case RequestNone:
    case RequestConsume:
    case RequestNotice:
    case RequestPrompt:
    case RequestPreference: return true;
    case RequestPanel:
        switch (r.panel) {
        case OpenWeek:
            return e.screen == AdventureScreen && e.role == TargetEndTurn && e.down && e.device == InputRight;
        case OpenDifficulty: return e.screen == AdventureScreen;
        case OpenCommander:
        case OpenAchievements: return e.screen == HeroScreen;
        case OpenPeons: return e.screen == TownScreen;
        default: return false;
        }
    case RequestEdit:
    case RequestTrainer: return validEditor(e, r, input);
    case RequestCareer: return (e.screen == HeroScreen || e.screen == MeetingScreen) && r.selection >= 0;
    case RequestBanner: return e.screen == HeroScreen && e.role == TargetArmy && unsigned(e.slot) < 7;
    case RequestUpgrade: return e.screen == TownScreen;
    case RequestMode:
    case RequestOrder:
    case RequestSurrender: return e.screen == BattleScreen && e.localSide;
    case RequestInspect:
        return (e.screen == AdventureScreen && e.role == TargetMap && e.hero >= 0 && e.hero == e.mapHero) ||
               (e.screen == BattleScreen && e.role == TargetGeneral && unsigned(e.slot) < 2);
    case RequestNavigate: return e.screen == AdventureScreen && e.role == TargetMap && e.down;
    case RequestLoad: return e.screen == AdventureScreen;
    default: return false;
    }
}

bool propose(const Listener& who, ScreenCommand& e, ScreenCommandResult& r, const Gesture* input,
             int previous = PromptNone)
{
    memset(&r, 0, sizeof(r));
    r.picture = -1;
    e.followers = followers(who, e);
    if (!emitOne(who, e, r))
        return false;
    const bool offered = input ? offeredHere(e, r, *input) : subjectAction(e, r.action);
    const bool dismissal = previous == PromptQuestion && e.reply == 1 && e.mapHero >= 0 &&
                           e.screen == AdventureScreen && e.role == TargetMap && e.mapHero != e.hero;
    const bool preference = previous == PromptQuestion && e.reply == 1 && e.followers.own &&
                            e.followers.count > 0 && r.pause != e.followers.idle;
    if (!offered || !coherent(e, r, !input) ||
        (r.action == RequestPreference ? !preference : r.pause != 0) ||
        (r.move == NavigateDismissHero && !dismissal) ||
        (previous != PromptNone && r.action != RequestNone && r.action != RequestConsume &&
         r.action != RequestPrompt && r.action != RequestNotice && r.action != RequestPreference &&
         r.move != NavigateDismissHero)) {
        rejectRequest(who, "inconsistent screen command");
        return false;
    }
    bool selected = false;
    for (int i = 0; i < 14; ++i)
        selected = selected || r.selected[i];
    ResourceDelta payment = {0};
    if (selected != (r.action == RequestUpgrade) || (selected && !upgradePayment(e, r, payment))) {
        rejectRequest(who, "invalid town upgrade order");
        return false;
    }
    return r.action != RequestNone;
}

// After a modal operation, only the listener that claimed this gesture
// can continue it. A changed map, player or window cancels the command.
bool currentScreen(const Listener& who, const ScreenCommand& e, const Gesture& input,
                   const MemoryActor& subject, int turn, const heroWindow* window)
{
    if (!activeListener(who) || !subject.current() || giCurPlayer != e.player ||
        !gpWindowManager || gpWindowManager->lastActive != window || gpGame->get_current_turn() != turn)
        return false;
    if (e.screen == BattleScreen) {
        if (!gpCombatManager || unsigned(gpCombatManager->currControl) >= 2 ||
            !gpCombatManager->IsLocalHuman[gpCombatManager->currControl])
            return false;
    } else if (gpGame->GetLocalPlayerGamePos() != e.player || !gpGame->IsLocalHuman(e.player))
        return false;
    if (e.role == TargetButton && e.screen != OptionsScreen) {
        ButtonOwner owner;
        if (!buttonOwner(Screen(e.screen), input.widgetId, owner) || owner.module != who.module ||
            owner.generation != who.generation || owner.name != input.owner.name)
            return false;
    }
    if (followerControl(who, e)) {
        const Followers fresh = followers(who, e);
        if (input.selected != gpGame->GetHero(THeroID(e.hero)) || (heroWin && heroWin->m_skillHero != e.hero) ||
            fresh.own != e.followers.own || fresh.count != e.followers.count || fresh.idle != e.followers.idle ||
            fresh.button != e.followers.button || fresh.held != e.followers.held)
            return false;
    }
    if (e.mapHero >= 0) {
        hero* target = input.pointer ? mapTarget(*input.pointer) : NULL;
        if (!target || target->id != e.mapHero || strcmp(target->name, e.mapName))
            return false;
    }
    return true;
}

void continueCommand(const Listener& who, ScreenCommand& e, ScreenCommandResult& r, const Gesture& input)
{
    if (!gpGame || !gpWindowManager || unsigned(e.player) >= kNumPlayers)
        return;
    const MemoryActor subject = e.mapHero >= 0 ? MemoryActor::forHero(e.mapHero, e.player) :
                                e.followers.own ? MemoryActor::forHero(e.hero, e.player) :
                                MemoryActor::forPlayer(e.player);
    const int turn = gpGame->get_current_turn();
    heroWindow* window = gpWindowManager ? gpWindowManager->lastActive : NULL;
    if (!currentScreen(who, e, input, subject, turn, window))
        return;
    for (e.step = 1; e.step <= 8; ++e.step) {
        const int question = r.prompt.kind;
        e.reply = showPrompt(r.prompt);
        if (!currentScreen(who, e, input, subject, turn, window) ||
            !propose(who, e, r, &input, question))
            return;
        if (r.action == RequestPrompt)
            continue;
        if (r.action == RequestNotice)
            notice(r.notice, r.picture, r.item, r.popup);
        else if (r.action == RequestPreference)
            store(AssassinsIdle, e.hero, r.pause);
        else if (r.action == RequestNavigate && r.move == NavigateDismissHero && input.pointer)
            selectMapHero(e, *input.pointer, true);
        return;
    }
    rejectRequest(who, "too many screen prompts");
}

bool deliver(ScreenCommand& e, const Gesture& input)
{
    const ButtonOwner& owner = input.owner;
    if (!owner.name.empty()) {
        if (owner.name.size() >= sizeof(e.button))
            return false;
        strcpy(e.button, owner.name.c_str());
        e.role = TargetButton;
    }
    Listener who;
    for (bool more = firstListener(onScreenCommand, who); more; more = nextListener(who)) {
        if (e.role == TargetButton && (owner.generation != who.generation || owner.module != who.module))
            continue;
        ScreenCommandResult r;
        if (!propose(who, e, r, &input))
            continue;
        if (r.action == RequestPrompt) {
            continueCommand(who, e, r, input);
            return true;
        }
        if (request(who, e, r, input))
            return true;
        // An unavailable monster forecast leaves the same gesture for
        // Advanced Classes. No other action shares a committed gesture.
        if (r.action != RequestPanel || r.panel != OpenWeek)
            return false;
    }
    return e.device == InputRight && e.down && e.role == TargetButton &&
           addedHelp(Screen(e.screen), input.widgetId);
}
} // namespace

bool screenCommand(ScreenCommand& e, ScreenCommandResult& r, Listener& who, const Listener* controls)
{
    e.mapHero = -1;
    e.mapName[0] = 0;
    const bool marked=e.screen==BattleMarginScreen && e.role==TargetMarkedSpell;
    if (marked && (!controls || controls->event!=onScreenControls || !activeListener(*controls)))
        return false;
    if (e.button[0] || !(marked || (e.role == TargetEnemyHero && e.screen == AdventureScreen) ||
        (e.role == TargetGuild && e.screen == TownScreen) ||
        (e.screen == GuildScreen && (e.role == TargetGuildSpell || e.role == TargetSpellbook))))
        return false;
    for (bool more = firstListener(onScreenCommand, who); more; more = nextListener(who))
        if ((!controls || !strcmp(who.module,controls->module)) && propose(who, e, r, NULL))
            return true;
    return false;
}

bool activateOption(const OptionButton& option)
{
    if (option.name.empty())
        return false;
    ScreenPlace at(OptionsScreen, TargetButton);
    at.button = option.name.c_str();
    if (clicked(at, false, 0, NULL))
        return true;
    Gesture input(-1, NULL, NULL, NULL);
    input.owner = option;
    ScreenCommand e = {0};
    e.player = giCurPlayer;
    e.screen = OptionsScreen;
    e.device = InputLeft;
    e.slot = e.digit = e.hero = e.actor = e.mapHero = -1;
    e.network = network();
    return deliver(e, input);
}

namespace {
// The place of a key in the catalog's list, which follows the scan codes
// of an American keyboard. The letters go by what the player's layout prints.
int catalogKey(int scan)
{
    const unsigned key = MapVirtualKeyA(scan, 1) & 255;
    if (key < 'A' || key > 'Z')
        return scan <= KEYCODE_F12 ? scan : 0;
    static const char rows[] = "QWERTYUIOP\0\0\0\0ASDFGHJKL\0\0\0\0\0ZXCVBNM";
    int at = 0;
    while (rows[at] != char(key))
        ++at;
    return KEYCODE_Q + at;
}

// Whose place on the screen it is: the hero or town of a row in a list,
// the one at the gate or inside, else the one the screen shows.
void findSubject(const ScreenCommand& e, hero* selected, ScreenPlace& at)
{
    at.who = selected;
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
    case TargetNextHero: case TargetEndTurn: case TargetBackpackArrow: case TargetSurrender: return true;
    default: return false;
    }
}

// A rule asked for the list of saved games. The map leaves for it only
// after the rule is done.
bool s_loadAsked;

// The general hooks see the input before the rules on the old event.
bool offerInput(const ScreenCommand& e, const message& msg, hero* selected, const type_point* pointer,
                const std::string& button)
{
    if (!gpGame)
        return false;
    ScreenPlace at(e.screen, e.role, e.slot);
    findSubject(e, selected, at);
    int modifiers = msg.qualifier;
    if (e.device == InputKeyboard)
        return e.down && keyPressed(at, catalogKey(msg.codeX & 255), modifiers);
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
        gpAdvManager->advWindow->UpdateHeroLocators(-1, true, true);
        gpAdvManager->ForceNewHover();
        gpAdvManager->Reseed(0, 0);
    }
    return true;
}
}

static bool describeItem(Screen screen, int id, hero* selected, bool popup, char* text, unsigned size)
{
    if (!handles(onDescribing) || !gpGame)
        return false;
    message msg;
    msg.id = MESSAGE_WIDGET;
    msg.codeY = id;
    ScreenCommand e = {0};
    e.screen = screen;
    e.slot = -1;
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

bool itemPopup(Screen screen, int id, hero* selected)
{
    char text[768] = "";
    if (!describeItem(screen, id, selected, true, text, sizeof(text)) || !*text)
        return false;
    NormalDialog(text, NORMAL_DIALOG_POPUP);
    return true;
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
        return -1;
    gpAdvManager->SeedTo(at);
    const pathCell* goal = gpSearchArray->get_cell(at, false);
    return goal && goal->visited ? goal->cost : -1;
}

bool screenInput(Screen screen, const message& msg, hero* selected, const type_point* pointer, bool* quickLoad)
{
    if (screen == AdventureScreen)
        noteEndTurn(msg);
    ScreenCommand e = {0};
    e.screen = screen;
    e.slot = e.digit = -1;
    Gesture input(msg.id == MESSAGE_WIDGET ? msg.codeY : -1, selected, pointer, quickLoad);
    const bool general = handles(onClicked) || handles(onKeyPressed);
    if (msg.id == MESSAGE_KEY_DOWN || msg.id == MESSAGE_KEY_UP) {
        if (!general && !handles(onScreenCommand))
            return false;
        e.down = msg.id == MESSAGE_KEY_DOWN;
        screenKey(e, MapVirtualKeyA(msg.codeX & 255, 1) & 255);
    } else if (msg.id == MESSAGE_WIDGET && (msg.codeX == widget::WIDGET_SELECT ||
               msg.codeX == widget::WIDGET_RIGHT_SELECT || msg.codeX == widget::WIDGET_DESELECT)) {
        e.down = msg.codeX != widget::WIDGET_DESELECT;
        e.device = (msg.qualifier & MESSAGE_MODIFIER_RIGHT) ||
                   msg.codeX == widget::WIDGET_RIGHT_SELECT ? InputRight : InputLeft;
        if (addedButton(msg.codeY)) {
            if (!buttonOwner(screen, msg.codeY, input.owner))
                return false;
            if (screen == HeroScreen && selected && heroWin && subscribed(onHeroCommand, input.owner.module.c_str()) &&
                heroButton(selected, input.owner, e.down != 0, e.device == InputRight, msg.qualifier))
                return true;
            e.role = TargetButton;
        } else {
            if (!general && !handles(onScreenCommand))
                return false;
            e.role = roleOf(e, msg);
        }
    } else
        return false;
    s_loadAsked = false;
    if (general && offerInput(e, msg, selected, input.pointer, input.owner.name)) {
        if (s_loadAsked && quickLoad)
            *quickLoad = true;
        return true;
    }
    if (!handles(onScreenCommand))
        return false;
    screenModifiers(e, msg.qualifier);
    e.hero = selected ? selected->id : -1;
    e.player = giCurPlayer;
    e.mapHero = -1;
    if (screen == AdventureScreen && e.role == TargetMap && e.down && input.pointer) {
        hero* target = mapTarget(*input.pointer);
        if (target) {
            e.mapHero = target->id;
            strncpy(e.mapName, target->name, sizeof(e.mapName) - 1);
        }
    }
    e.scanner = trainingOption(Scanner);
    e.tool = currentTool();
    e.localSide = screen == BattleScreen && gpCombatManager && unsigned(gpCombatManager->currControl) < 2 &&
                  gpCombatManager->IsLocalHuman[gpCombatManager->currControl];
    e.people = screen == BattleScreen && gpCombatManager && gpCombatManager->IsHuman[0] && gpCombatManager->IsHuman[1];
    e.actor = e.localSide ? selectedUnit(*gpCombatManager) : -1;
    e.network = network();
    e.heldA = screen == TownScreen && (GetKeyState('A') & 0x8000) != 0;
    e.upgrades.wallet.player = -1;
    if (screen == TownScreen && (e.heldA || e.role == TargetButton) && e.device == InputLeft &&
        gpTownManager && gpTownManager->currTown)
        townOffers(*gpTownManager->currTown, e.upgrades);
    e.magicWeek = read(CurrentMagicWeek, 0);
    if (screen == AdventureScreen && e.device == InputRight && e.role == TargetKingdom &&
        handles(onScreenCommand) && unsigned(giCurPlayer) < kNumPlayers) {
        for (int i = 0; i < NUM_RESOURCES; ++i)
            e.stockChanges[i] = int(unsigned(gpGame->player[giCurPlayer].resources[i]) -
                                    unsigned(read(PreviousStock, giCurPlayer * 8 + i)));
    }
    return deliver(e, input);
}
} // namespace Era
