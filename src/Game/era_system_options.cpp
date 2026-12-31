#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "advmgr.h"
#include "era.h"
#include "era_before_battle.h"
#include "era_battle_keys.h"
#include "era_buttons.h"
#include "era_creature_view.h"
#include "era_health_bars.h"
#include "era_display.h"
#include "era_language.h"
#include "era_language_window.h"
#include "era_map_drag.h"
#include "era_options_window.h"
#include "era_panels.h"
#include "era_profile.h"
#include "era_repairs.h"
#include "era_settings.h"
#include "era_sounds.h"
#include "era_system_options.h"
#include "era_window.h"
#include "bridge.h"
#include "cmbtmgr.h"
#include "game.h"
#include "hdoptions.h"
#include "inputmgr.h"
#include "kb.h"
#include "mainmenu.h"
#include "misc.h"
#include "prefs.h"
#include "soundmgr.h"
#include "systemoptionswindow.h"
#include "text.h"
#include "textresource.h"

#include <string>
#include <vector>

namespace Era {
namespace {

// What stands on the leather and the other half of a carved line.
enum { EdgeColor = 0x7b29, GrooveColor = 0x3102 };
const char ListSprite[] = "gspsys0.def";
// The two of gConfig.walkSpeed.
enum { ComputerSpeed, PlayerSpeed };

std::string words(const std::string& place) { return modText("era.opt." + place); }

// Original bug: the hint of "Quit" has no line break before the hotkey and
// spells "Deskop", and that of "Save" begins with a letter of another alphabet.
std::string mended(std::string hint)
{
    if (!originalRepairs())
        return hint;
    std::string::size_type at = hint.find(".(");
    if (at != std::string::npos)
        hint.insert(at + 1, "\n");
    at = hint.find("Deskop");
    if (at != std::string::npos)
        hint.insert(at + 4, "t");
    at = hint.find("Save the current game");
    if (at != std::string::npos && at > 0 && hint[at - 1] != '\n')
        hint.erase(at - 1, 1);
    return hint;
}

// After a change of a setting that something hears or shows at once. "before" is the old value.
typedef void (*Effect)(int before);

// The sliders of the game's own window set the volume even while the sound is off.
class Audible {
    int m_saved;

public:
    Audible() : m_saved(gpSoundManager->m_playSounds) { gpSoundManager->m_playSounds = true; }
    ~Audible() { gpSoundManager->m_playSounds = m_saved; }
};

void musicChanged(int)
{
    Audible audible;
    gpSoundManager->AdjustMusicVolumes();
    if (gConfig.musicOn)
        gConfig.lastMusicVolume = gConfig.musicOn;
}

void effectsChanged(int before)
{
    {
        Audible audible;
        gpSoundManager->AdjustSoundVolumes();
    }
    if (gConfig.soundOn)
        gConfig.lastSoundVolume = gConfig.soundOn;
    // SoundSettings: silence ends the sounds of the map, and they begin again after it.
    if (!before || !gConfig.soundOn)
        switchMapSounds();
}

void mapSoundsChanged(int) { switchMapSounds(); }

void clicksChanged(int) { switchClickSounds(); }
void dragChanged(int) { mapScrollingChanged(); }
void enemySpeedChanged(int)
{
    gConfig.BlackoutComputer = gConfig.walkSpeed[ComputerSpeed] == TSystemOptionsWindow::AI_SPEED_BLACKOUT_VALUE;
}
void quickCombatChanged(int)
{
    gConfig.QuickCombat = settings().quickCombatType != ManualCombat;
    if (gHDOptions.active && gHDOptions.hdPlus && gHDOptions.quickCombat != (gConfig.QuickCombat != 0))
        gHDOptions.SetQuickCombat(gConfig.QuickCombat != 0);
}

//          18            168            318
//   +-------------------------------------------+
//   | [ General ]  [Adventure Map]  [ Combat ]   |  18
//   |  .-- Title --. |  .-- Title --.            |  62   pages: 28 and 258, rows 30 apart
//   |  text      [v] |  text      [v]            |  92
//   |     ...        |     ...                   |
//   |  .-- Title --. |---------------------------|  293
//   |  [  button  ]  |    [Load]    [Save]       |  301
//   |  [  button  ]  |    [Restart] [Main menu]  |  359
//   |                |    [Quit]    [Return]     |  417
//   +-------------------------------------------+
//                   240
class SystemOptionsWindow : public PanelWindow {
    enum { Width = 481, Height = 487, Left = 28, Right = 258, Column = 195, Row = 30, ListRows = 5 };
    enum Page { GeneralPage, MapPage, CombatPage, PageCount };
    enum Action { ShowPage = 1, Change, Press, Leave, Explain };
    enum { List = 1, HealthBarEntry = -1 };   // the slider, and a button that is no row of m_entries

    // What a click on a part of the page does.
    struct Setting {
        int* target;
        int value;
        Effect effect;
        bool silent;        // a button has sounded already
    };
    struct Entry : OptionButton {
        void (*open)();     // of a plugin. The list of the languages needs its place and has none
    };

    const OptionsPlace m_place;
    int m_page;
    bool m_changed;
    std::vector<Setting> m_choices;
    std::vector<Entry> m_entries;
    PanelSlider* m_list;

    // The part of a row, a button or a step that is clicked.
    Part& changes(Part& part, int& target, int value, Effect effect, const std::string& hint)
    {
        Setting made = { &target, value, effect, part.kind == Part::Press };
        m_choices.push_back(made);
        part.atOnce = part.kind != Part::Press;
        return part.does(Change, m_choices.size() - 1).says(hint);
    }

    void framed(int x, int y, int w, int h) { outline(x - 1, y - 1, w + 2, h + 2, EdgeColor); }

    void title(int x, int y, const std::string& place)
    {
        framed(x, y + 1, Column, 22);
        shade(x, y + 1, Column, 22, words(place + ".name"), "medfont.fnt", font::HEADING);
    }

    // text .......... [v]     163 points of text, then the picture in its frame
    Part& mark(int x, int y, const char* sprite, bool on, int& target, int value, Effect effect, const std::string& place,
              bool useless)
    {
        label(x, y, 163, 24, words(place + ".name"), "medfont.fnt", font::PRIMARY, font::VERT_CENTER_JUSTIFIED);
        framed(x + 163, y, 32, 24);
        Part& box = icon(x + 163, y, sprite, on);
        box.useless = useless;
        // Disabled boxes retain their right-click text in the original
        // widget, but do not receive button messages.
        if (useless)
            box.says(words(place + ".hint"));
        else
            changes(box, target, value, effect, words(place + ".hint"));
        return box;
    }
    Part& check(int x, int y, const std::string& place, int& target, Effect effect = NULL, bool useless = false)
    {
        return mark(x, y, "sysopchk.def", target != 0, target, !target, effect, place, useless);
    }
    // One of the rows. "place" is that of the title, each row has its own.
    void radio(int x, int y, const std::string& place, const char* const* rows, int count, int& target, Effect effect,
               bool useless)
    {
        title(x, y, place);
        for (int i = 0; i < count; ++i)
            mark(x, y + Row * (i + 1), "sysoprad.def", target == i, target, i, effect, rows[i], useless);
    }

    // Buttons of the game side by side, all with the same gap. The chosen one is lit.
    void buttons(int x, int y, const std::string& place, const char* const* sprites, int count, int w, int& target,
                 int first, Effect effect = NULL)
    {
        title(x, y, place);
        framed(x, y + 24, Column, 33);
        const int gap = (Column - count * w) / (count + 1);
        for (int i = 0; i < count; ++i) {
            Part& one = pressable(x + 1 + gap + i * (w + gap), y + 25, w, 32, sprites[i], "", "smalfont.fnt", font::PRIMARY);
            changes(one, target, first + i, effect, words(place + ".hints." + numberText(i)));
            one.useless = target == first + i;
        }
    }

    // Ten steps. The panel shows them all, and the chosen one lies over it.
    void steps(int x, int y, const std::string& place, int& target, Effect effect = NULL)
    {
        title(x, y, place);
        framed(x, y + 24, Column, 40);
        plate(x, y + 24, Column, 40, "gsp10pnl.pcx");
        for (int i = 0; i < 10; ++i) {
            const int left = x + 4 + 19 * i;
            Part& one = target == i ? icon(left, y + 27, "syslb.def", i) : label(left, y + 27, 18, 36, "", "smalfont.fnt", 0);
            changes(one, target, i, effect, words(place + ".hints." + numberText(i)));
        }
    }

    void listed(int x, int y, const std::string& caption, const std::string& hint, int number)
    {
        framed(x + 2, y - 1, 190, 24);
        // It is yellow in every state, as text in braces is.
        const std::string text = !caption.empty() && caption[0] == '{' ? caption : "{" + caption + "}";
        pressable(x + 2, y - 1, 190, 24, ListSprite, text, "medfont.fnt", font::PRIMARY).does(Press, number).says(hint);
    }

    void command(int column, int row, const char* sprite, int result, const char* hint, int key, bool useless)
    {
        enum { Lowered, Raised };   // the frames of these buttons
        Part& one = pressable(245 + 113 * column, 301 + 58 * row, 100, 48, sprite, "", "smalfont.fnt", font::PRIMARY);
        one.frame = Raised;
        one.down = Lowered;
        one.useless = useless;
        one.does(Leave, result).says(mended(words(std::string("common.") + hint + ".hint"))).key(key);
        if (result == DIALOG_RETURN_OK)
            one.key(KEYCODE_ENTER).key(KEYCODE_O);
    }

    void general();
    void adventure();
    void combat();
    void commands();
    void collect();
    bool agreed(int result);

protected:
    virtual void build();
    virtual void act(int action, int value);
    virtual void explain(int, int)
    {
        const Part* part = partUnderMouse();
        if (part && !part->hint.empty())
            showPopup(part->hint.c_str());
    }

public:
    explicit SystemOptionsWindow(OptionsPlace place)
        : PanelWindow(-1, -1, Width, Height, true, BoxFrame), m_place(place),
          m_page(place == FromMenu ? GeneralPage : place == FromMap ? MapPage : CombatPage), m_changed(false)
    {
        collect();
        append(m_list = new PanelSlider(*this, List, true));
        ready();
    }
    bool changed() const { return m_changed; }
};

// The buttons below "Other Settings": the plugins first, then the scripts of the game.
void SystemOptionsWindow::collect()
{
    m_entries.clear();
    Entry one;
    one.caption = languageCaption();
    one.open = NULL;
    m_entries.push_back(one);
    one.caption = ruleBookTitle();
    one.help = "Review the rules active in this profile.";
    one.open = showRuleBook;
    m_entries.push_back(one);
    one.caption = modText("eci.settings.button_name");
    one.help = modText("eci.settings.button_hint");
    one.open = creatureInfoOptions;
    if (!one.caption.empty())
        m_entries.push_back(one);
    const std::vector<OptionButton> scripts = optionButtons();
    for (int i = 0; i < scripts.size(); ++i) {
        if (scripts[i].caption.empty())
            continue;
        static_cast<OptionButton&>(one) = scripts[i];
        one.open = NULL;
        m_entries.push_back(one);
    }
}

void SystemOptionsWindow::general()
{
    static const char* const quality[] = { "sysob13.def", "sysob12.def" };
    buttons(Left, 62, "system.videoQuality", quality, 2, 94, gConfig.PreferBink, false);
    check(Left, 152, "system.videoSubtitles", gConfig.VideoSubtitles);
    check(Left, 182, "system.buildingOutlines", gConfig.TownOutlines);
    check(Left, 212, "system.spellBookAnimation", gConfig.AnimateSpellBook);

    title(Left, 272, "system.otherSettings");
    // CreateImportedSettingsPanel keeps the language selector above the scrolling list.
    const int first = m_entries.size() > ListRows ? m_list->currentState : 0;
    for (int i = 0; i < m_entries.size() && i < ListRows; ++i) {
        const int row = i == 0 ? 0 : first + i;
        listed(Left, 302 + Row * i, m_entries[row].caption, m_entries[row].help, row);
    }

    title(Right, 62, "system.soundSettings");
    check(Right, 92, "system.backgroundSound", settings().backgroundLooping, mapSoundsChanged);
    check(Right, 122, "system.alternativeButtonClick", settings().alternativeClick, clicksChanged);
    steps(Right, 152, "system.musicVolume", gConfig.musicOn, musicChanged);
    steps(Right, 222, "system.effectsVolume", gConfig.soundOn, effectsChanged);
}

void SystemOptionsWindow::adventure()
{
    static const char* const own[] = { "sysopb1.def", "sysopb2.def", "sysopb3.def", "sysopb4.def" };
    static const char* const others[] = { "sysopb5.def", "sysopb6.def", "sysopb7.def", "sysopb8.def" };
    static const char* const scroll[] = { "sysopb9.def", "sysob10.def", "sysob11.def" };
    static const char* const battles[] = { "map.quickCombatManual", "map.quickCombatMana", "map.quickCombatManaFree",
                                           "map.quickCombatAsk" };
    const bool tutorial = running() && gpGame->is_tutorial;
    settings().quickCombatType = quickCombatShown();
    buttons(Left, 62, "map.playerSpeed", own, 4, 46, gConfig.walkSpeed[PlayerSpeed],
            TSystemOptionsWindow::HERO_SPEED_WALK);
    buttons(Left, 132, "map.enemySpeed", others, 4, 46, gConfig.walkSpeed[ComputerSpeed],
            TSystemOptionsWindow::HERO_SPEED_CANTER, enemySpeedChanged);
    buttons(Left, 202, "map.scrollSpeed", scroll, 3, 62, gConfig.WindowScrollSpeed, SCROLL_SPEED_SLOW);
    check(Left, 272, "map.showRoute", gConfig.ShowRoute);
    check(Left, 302, "map.moveReminder", gConfig.MoveReminder, NULL, tutorial);
    check(Left, 332, "map.autoSave", gConfig.AutoSave);
    check(Left, 362, "map.smoothMapScroll", settings().smoothMapScroll, dragChanged);

    radio(Right, 62, "map.quickCombat", battles, 4, settings().quickCombatType, quickCombatChanged,
          tutorial || m_place == FromBattle);
    check(Right, 242, "map.battleSave", settings().saveBeforeBattle);
}

void SystemOptionsWindow::combat()
{
    static const char* const creatures[] = { "combat.noCreatureInfo", "combat.allStatistics", "combat.onlySpells" };
    title(Left, 62, "combat.gridSettings");
    check(Left, 92, "combat.showHexGrid", gConfig.bCombatShowEntireGrid);
    check(Left, 122, "combat.movementShadow", gConfig.iCombatGridLevel);
    check(Left, 152, "combat.cursorShadow", gConfig.bCombatShowMouseHex);
    title(Left, 182, "combat.autoCombat");
    check(Left, 212, "combat.autoCreatures", gConfig.AutoCreatures);
    check(Left, 242, "combat.autoSpells", gConfig.AutoSpells);
    check(Left, 272, "combat.autoCatapult", gConfig.AutoCatapult);
    check(Left, 302, "combat.autoBallista", gConfig.AutoBallista);
    check(Left, 332, "combat.autoFirstAidTent", gConfig.AutoFirstAidTent);
    check(Left, 362, "combat.autoQuick", settings().quickAutoResolve);
    steps(Left, 392, "combat.animationSpeed", gConfig.iCombatSpeed);

    radio(Right, 62, "combat.creatureInfo", creatures, 3, gConfig.iCombatViewArmy, NULL, false);
    // Both side panels need room beside the battle window.
    Part& queue = check(Right, 182, "combat.battleQueue", settings().battleQueue, NULL,
                        m_place == FromBattle || !roomForPanels());
    if (!roomForPanels())
        queue.does(Explain).says(words("combat.battleQueue.hint") + "\n\n" + words("combat.battleQueue.name") + " >= " +
                                 numberText(PanelsWidth) + " x " + numberText(PanelsHeight));
    check(Right, 212, "combat.healthBar", settings().healthBar);
    listed(Right, 242, words("combat.healthBar.button"), words("combat.healthBar.hint"), HealthBarEntry);
}

void SystemOptionsWindow::commands()
{
    const bool menu = m_place == FromMenu;
    if (!menu) {
        command(0, 0, "soload.def", TMainMenu::LOAD_GAME_ID, "load", KEYCODE_L, false);
        command(1, 0, "sosave.def", TMainMenu::SAVE_GAME_ID, "save", KEYCODE_S, m_place != FromMap);
        command(0, 1, "sorstrt.def", TMainMenu::RESTART_ID, "restart", KEYCODE_R, false);
        command(1, 1, "somain.def", TMainMenu::MAIN_MENU_ID, "menu", KEYCODE_M, false);
        command(0, 2, "soquit.def", TMainMenu::QUIT_ID, "quit", KEYCODE_Q, false);
    }
    command(1, 2, "soretrn.def", DIALOG_RETURN_OK, "return", KEYCODE_ESCAPE, false);
}

void SystemOptionsWindow::build()
{
    static const char* const pages[] = { "system", "map", "combat" };
    m_choices.clear();
    if (m_page == GeneralPage && m_entries.size() > ListRows)
        m_list->place(Left + Column, 302 + Row, Row * (ListRows - 1) - 6, m_entries.size() - 1, ListRows - 1);
    else
        m_list->set_visible(false);
    outline(240, 62, 1, 407, EdgeColor);
    outline(241, 62, 1, 407, GrooveColor);
    outline(241, 293, 220, 1, EdgeColor);
    outline(242, 294, 220, 1, GrooveColor);
    for (int i = 0; i < PageCount; ++i) {
        const std::string place = pages[i];
        Part& tab = pressable(18 + 150 * i, 18, 146, 40, "gspsys1.def", words(place + ".name"), "bigfont.fnt", font::HEADING);
        tab.does(ShowPage, i).says(words(place + ".hint")).key(KEYCODE_1 + i);
        tab.useless = i == m_page;
    }
    switch (m_page) {
    case GeneralPage: general(); break;
    case MapPage: adventure(); break;
    case CombatPage: combat(); break;
    }
    commands();
}

// "Return" and "Save" need no question. A restart from the map asks after the window has closed.
bool SystemOptionsWindow::agreed(int result)
{
    int question;
    switch (result) {
    case TMainMenu::LOAD_GAME_ID:
    case TMainMenu::MAIN_MENU_ID:
    case TMainMenu::QUIT_ID:
        question = GENERAL_TEXT_UNSAVED_GAME_COMMAND_CONFIRM;
        break;
    case TMainMenu::RESTART_ID:
        if (m_place != FromBattle)
            return true;
        question = GENERAL_TEXT_RESTART_GAME_PROMPT;
        break;
    default:
        return true;
    }
    NormalDialog((*GameText)[question], NORMAL_DIALOG_YESNO);
    return gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
}

void SystemOptionsWindow::act(int action, int value)
{
    switch (action) {
    case ShowPage:
        m_page = value;
        refresh();
        break;
    case Change: {
        // The list is made anew with the parts.
        const Setting chosen = m_choices[value];
        const int before = *chosen.target;
        if (chosen.value == before)
            break;
        const bool volume = chosen.target == &gConfig.musicOn || chosen.target == &gConfig.soundOn;
        if (volume && !before && !gpSoundManager->ds) {
            NormalDialog((*GameText)[GENERAL_TEXT_SYSTEM_OPTIONS_AUDIO_UNAVAILABLE], NORMAL_DIALOG_DEFAULT);
            break;
        }
        *chosen.target = chosen.value;
        if (chosen.effect)
            chosen.effect(before);
        m_changed = true;
        refresh();
        if (!chosen.silent)
            clickSound();
        break;
    }
    case Press:
        if (value < 0) {
            healthBarOptions();
        } else if (m_entries[value].open) {
            m_entries[value].open();
        } else if (m_entries[value].name.empty()) {
            const Part& row = *partUnderMouse();
            LanguageEntry entry = { x + row.x, y + row.y, row.w, row.h, ListSprite, false };
            if (chooseLanguage(entry))
                collect();
        } else {
            activateOption(m_entries[value]);
        }
        refresh();
        break;
    case Leave:
        if (agreed(value))
            leave(value);
        break;
    }
}
}

int systemOptions(OptionsPlace place)
{
    int result;
    {
        SystemOptionsWindow window(place);
        result = window.run();
        // ERA_SystemOptionsExtension 0x100167FC also retries a failed save
        // after a visit without any further changes.
        if (!window.changed() && !settings().retrySave)
            return result;
    }
    WritePrefs();
    if (!saveSettings())
        NormalDialog(fillText(words("system.saveError"), "registry.reg").c_str(), NORMAL_DIALOG_DEFAULT);
    return result;
}

void menuOptions() { systemOptions(FromMenu); }

void leaveBattle(int command)
{
    switch (command) {
    case TMainMenu::LOAD_GAME_ID:
    case TMainMenu::RESTART_ID:
    case TMainMenu::MAIN_MENU_ID:
    case TMainMenu::QUIT_ID:
        gpCombatManager->LeaveBattle(command);
    }
}
}
