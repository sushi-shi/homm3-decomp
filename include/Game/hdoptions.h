#ifndef HOMM3_HDOPTIONS_H
#define HOMM3_HDOPTIONS_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "hdini.h"
#include "openglsettings.h"

// The items of the menus an edition can place anew, in the order of its
// Pack.ini: the campaign sets, the New Game menu, the main menu; then the
// sign "New Game" or "Load Game" of the New Game menu.
enum EMenuItem {
    MENU_SET_SHADOW_OF_DEATH,
    MENU_SET_ARMAGEDDONS_BLADE,
    MENU_SET_RESTORATION_OF_ERATHIA,
    MENU_SET_CUSTOM,
    MENU_SET_EXIT,
    MENU_SINGLE_PLAYER,
    MENU_MULTIPLAYER,
    MENU_CAMPAIGN,
    MENU_TUTORIAL,
    MENU_BACK,
    MENU_NEW_GAME,
    MENU_LOAD_GAME,
    MENU_HIGH_SCORES,
    MENU_CREDITS,
    MENU_QUIT,
    MENU_BUTTON_COUNT,
    MENU_NEW_LOAD_SIGN = MENU_BUTTON_COUNT,
    MENU_ITEM_COUNT
};

// The options of the HD edition of the game. They live in the HD data
// folder beside the executable:
//
//     _HD3_Data\Settings\sod.ini              the player's settings
//     _HD3_Data\Settings\#default#sod.ini     the shipped defaults
//     _HD3_Data\Settings\#common.ini          shared by every edition
//     _HD3_Data\Lang\#en.ini ...              HD's own texts (hdtext.h)
//     _HD3_Data\Common, Packs\<name> ...      replacement art (resource
//                                             folders, HDStartUp)
//
// Without the folder every member keeps the value set by the
// constructor, which leaves the game exactly as it was, and active is
// false. With it, Load gives each option the value of the player's
// file, else of the shipped defaults, else of #common.ini, else the
// value a fresh installation runs with (the default written after each
// member below). A few options are read from the player's file alone,
// as marked. When the player's file is missing it is made from the
// shipped defaults. sod.ini is the file of the Complete edition; a
// "<#name>" on the command line picks another edition's folder under
// _HD3_Data\Compability, whose Pack.ini names its settings file.
struct THDOptions {
    // The HD data folder exists, and with it every HD behavior.
    bool active;
    // The folder (...\_HD3_Data), empty when it is missing.
    std::string dataFolder;
    // The edition folder under Compability (#com_en).
    std::string editionPack;

    // What the Pack.ini of an edition, or of another resource folder,
    // says about menus with their own pictures: the Russian Shadow of
    // Death and the Polish gold edition have buttons of other sizes.
    //
    // The places of the menu items on the 800 x 600 canvas
    // (ReplaceMainMenuItems with MainMenuItemsRects, ReplaceNewLoadGame
    // with NewLoadGameRect). An item with a width of 0 keeps the game's.
    struct TMenuPlace {
        i32 x;
        i32 y;
        i32 width;
        i32 height;
    };
    TMenuPlace menuPlaces[MENU_ITEM_COUNT];
    // NotPlaySodCredits: there is no film behind the menus, and the
    // credits roll without one.
    bool noMenuFilm;

    // Language (player's file only): HD's text file in Lang. "#en.ini".
    std::string language;

    // Graphics.Resolution (player's file only): the game screen, width and
    // height. Outside 800..4000 x 600..4000 the size comes from the
    // desktop: 664 rows and the monitor's shape. 1 x 1.
    i32 resolutionX;
    i32 resolutionY;
    // UI.HiRezCore (player's file only). Off keeps the 800 x 600 screen
    // and every window in its original place. On.
    bool hiRezCore;
    // Graphics.v2.Mode: how the picture reaches the screen, 0..6 (-1 and
    // values from 7 up choose 5, or 6 in a Steam copy; with
    // Sys.UnlockGogOverlay a GOG copy takes 6 unless 3 was chosen;
    // presenter.h). 5.
    i32 presentationMode;
    // Graphics.MaximizedMode: resizable windows start maximised, and the
    // automatic screen size fits the work area. Off.
    bool maximizedMode;
    // Graphics.Fullscreen.Minimize. Off: Shift+Esc minimises a full-screen
    // game. On: Shift+Esc reaches the game, and the full-screen game
    // minimises when it loses the focus. Off.
    bool fullscreenMinimize;
    // Graphics.DD.Scaling: filter of the resizable 16-bit window, 0..3. 2.
    i32 windowScalingFilter;
    // Graphics.GDI.Scaling: filter of the 32-bit window, 0..6. 2.
    i32 gdiScalingFilter;
    // Graphics.OpenGL.*: the OpenGL window of modes 3 and 6. All of them are
    // read from the player's file only, but for the filter.
    TOpenGlOptions openGl;
    // Graphics.Threads: threads that scale the 32-bit window, 1..16 and
    // no more than the processors; 0 (not chosen) is one a processor, at
    // most 4 before Windows Vista. 1 when Sys.UseSingleCpuCore is on. 0.
    i32 scalingThreads;
    // Graphics.NewTrue32: which 32-bit picture path to take. 0.
    i32 newTrue32;
    // Graphics.SystemCursors: Windows cursors made from the game's
    // pointer frames instead of the drawn pointer (systemcursors.h);
    // mode 5 always has them. On.
    bool systemCursors;
    // Graphics.AdvMap.Threads: threads drawing the adventure map; 0 off,
    // -1 one per processor, 1..16. 0 when Sys.UseSingleCpuCore is on. -1.
    i32 adventureMapThreads;
    // Graphics.AdvMap.ShowFPS: a frame counter on the adventure map, for
    // testing. Off.
    bool adventureMapShowFps;

    // UI.AdvMgr.HigherFPS (player's file only): map scrolling and hero
    // movement at 60 frames a second; 0 off, 1 on, 2 on while the game
    // draws fast enough (cursor.cpp). In the OpenGL modes 3 and 6 a 2
    // counts as 1. 2.
    i32 higherFps;
    // UI.AdvMgr.DragMap: drag the adventure map with the right or middle
    // button, a middle click opening the quick menu; 2 also stops the map
    // scrolling at the screen's edge and leaves the pointer free at the
    // edge of a full screen. 0: no drag, a middle release opens the menu. 1.
    i32 dragMap;
    // UI.ClipCursor: keep the pointer in the picture. 0 never in a window,
    // 1 while Ctrl is held, 2 Ctrl+Enter switches it. A full screen keeps
    // it unless UI.AdvMgr.DragMap is 2. 1.
    i32 clipCursor;
    // UI.DarkTransitions: on a screen smaller than 808 x 608 the screen
    // fades between windows, except when a battle closes. Off, or on a
    // larger screen, only the adventure map fades in and out of its
    // loading screen (EScreenFadeScope). On.
    bool darkTransitions;
    // UI.Battle.HighlightOnHover: battle hexes and stacks under the pointer
    // are highlighted. Off.
    bool battleHighlightOnHover;
    // UI.Battle.Highlight.Lava.White: the movement shading is white on
    // lava fields. On.
    bool battleLavaShadingWhite;
    // UI.Ext.ScenarioMgr.Folders: folders in the scenario and saved game
    // lists. On.
    bool scenarioFolders;
    // UI.Ext.TownMgr.AvailableInsteadGrowth: the town screen shows the
    // creatures for hire instead of the weekly growth. On.
    bool townShowsAvailableCreatures;
    // UI.QuickArmyManagementMode: variant of the quick army management
    // keys. 0.
    i32 quickArmyManagementMode;
    // UI.RecruitDlg.AutoSet: the recruit window starts with a number
    // already chosen. On.
    bool recruitAutoSet;
    // UI.RecruitDlg.AutoSet.Max: that number is the most the player can
    // afford instead of one. Off.
    bool recruitAutoSetMax;
    // UI.Tavern.InviteHero: the player picks the tavern hero, single
    // player only. Off.
    bool tavernInviteHero;
    // UI.SpaceAsEnter: Space acts as Enter in dialogs. On.
    bool spaceAsEnter;
    // UI.CapsAsEnter: Caps Lock acts as Enter. Off.
    bool capsAsEnter;
    // UI.Town.SpaceAsEnter: Space acts as Enter in the town screen. Off.
    bool townSpaceAsEnter;

    // HD+: the competitive layer (timers, simultaneous turns, network
    // rules) and the changes tied to it. On.
    bool hdPlus;
    // Misc.TournamentSaver: an autosave every day in its own folder. On.
    bool tournamentSaver;
    // Misc.BattleSaver: a save before each battle. On.
    bool battleSaver;
    // Memory.Mod: nothing reads it. 0.
    i32 memoryMod;
    // Hacky.Hack: nothing reads it. 0.
    i32 hackyHack;

    // Sys.NoCD: the game does not look for its disc. On.
    bool noCD;
    // Sys.CPU.SmartReduceUsage: how the message loop waits when idle: 0
    // not at all, 1 unless the player has just used the mouse or the
    // keyboard, 2 always (Process1WindowsMessage). 1.
    i32 cpuIdleMode;
    // Sys.WriteToIniInsteadRegistry: the game's own preferences (volumes,
    // speeds, combat options...) are kept in the player's settings file
    // instead of the registry. On.
    bool preferencesInSettingsFile;
    // Sys.UseSingleCpuCore: the game runs on one processor, the last one.
    // Off.
    bool useSingleCpuCore;
    // Sys.UnlockGogOverlay: the GOG Galaxy overlay may load; a GOG copy
    // is then shown with OpenGL (Graphics.v2.Mode). Off.
    bool unlockGogOverlay;
    // Sys.FullDump: a crash dump holds the whole memory. Off.
    bool fullCrashDump;
    // Sound.NewerLibraries: which sound library plays. On.
    bool newerSoundLibraries;
    // Debug.Multi.Count (player's file only): any number above 0 runs the
    // first four copies of the game in windows in the screen's corners,
    // for testing (HDPlaceWindow). 0.
    i32 debugInstanceCount;
    // Sys.AutoLobbyIn (player's file only): with Debug.Multi.Count, skip
    // the intro and first-run screens. Off.
    bool autoLobbyIn;

    // Packs (player's file only): folders of _HD3_Data\Packs whose files
    // replace the game's resources; a later pack wins. None.
    std::vector<std::string> packs;

    // Remembered state, written back to the player's file when the game
    // changes it.
    //
    // UI.AdvMgr.SkipMapMsgs: messages of visited map objects are skipped.
    // On.
    bool skipMapMessages;
    // UI.Battle.Queue: the queue of stacks is shown in battle. On.
    bool battleQueue;
    // UI.Battle.ShowAlwaysHeroInfo: both heroes' panels stay on a wide
    // battle screen. On.
    bool battleHeroInfoAlways;
    // HD.QuickCombat: the quick combat setting. On.
    bool quickCombat;
    // UI.Ext.ScenarioMgr.Settings: the choices of the new game window,
    // one value each.
    std::vector<i32> scenarioSettings;
    // Window.Position, Window.Monitor (player's file only): where the
    // window was, relative to the monitor of that name (the primary one
    // when empty). 0, 0.
    i32 windowX;
    i32 windowY;
    std::string windowMonitor;

    THDOptions();
    // Read every option; called once at start-up, before EarlySetup.
    void Load();

    // The game keeps its own preferences in the settings file.
    bool PreferencesInSettingsFile() const
    {
        return active && preferencesInSettingsFile;
    }
    // The player's file, for the game's preferences and the keys the
    // options above do not cover. Save writes it at once.
    THDIni& Settings() { return m_settings; }
    void SaveSettings() const;
    // Read the player's file again: another copy of the game may have
    // changed it.
    void ReloadSettings();
    // Take the menu places of a resource folder's Pack.ini.
    void ReadMenuPlaces(const THDIni& pack);
    // A path in the HD data folder.
    std::string DataPath(const char* relative) const;

    // Writers of the remembered state; each saves the file.
    void SetSkipMapMessages(bool skip);
    void SetBattleQueue(bool shown);
    void SetBattleHeroInfoAlways(bool shown);
    void SetQuickCombat(bool on);
    void SetScenarioSetting(i32 index, i32 value);
    // The whole list of scenarioSettings: read again from the file
    // (another copy of the game may have changed it), and written at
    // once.
    void ReloadScenarioSettings();
    void SetScenarioSettings(const std::vector<i32>& values);
    void SetWindowPlace(i32 x, i32 y, const char* monitor);
    // Write one of openGl to its key, Graphics.OpenGL.<name>.
    void SaveOpenGlOption(const char* name, i32 value);
    void SaveOpenGlColors();

private:
    void LoadEdition(THDIni& defaults, THDIni& common);
    void LoadOptions(const THDIni& defaults, const THDIni& common);
    void LoadOpenGlOptions(i32 filter);

    std::string m_settingsPath;
    THDIni m_settings;
};

extern THDOptions gHDOptions;

// Start-up after Load: HD's texts, the crash report, the resource folders
// and the processor choice. Called once from WinMain.
void HDStartUp();

class widget;
// Move a menu's button or sign to the place the edition gives it
// (THDOptions::menuPlaces), when it gives one.
void PlaceMenuItem(widget* item, EMenuItem which);

class Bitmap816;
// One of HD's own 8-bit pictures (hd_fr_l.bmp...) from the resource
// folders, not cached. The HD screens cannot be drawn without them, so
// a missing one is named in a message and the game stops.
Bitmap816* HDRequiredPicture(const char* fileName);

// Keys that the shipped #default#default.ini offers but this edition of
// the game sets in code: whatever a settings file says, these are the
// values, so they are constants and not options. Each applies only when
// gHDOptions.active.
//
// Fix.*: repairs of the game, all on.
const bool kHDFixAutofixMap = true;                    // Fix.AutofixMap
const bool kHDFixCosmetic = true;                      // Fix.Cosmetic
const bool kHDFixArtMerchantBackpack = true;           // Fix.Crit.ArtMerchantDlg.Backpack
const bool kHDFixDoubleDeleteNetMessage = true;        // Fix.Crit.DoubleDeleteNetMsg
const bool kHDFixFirstStart = true;                    // Fix.Crit.FirstStart
const bool kHDFixMapsOver5000 = true;                  // Fix.Crit.MapsOver5000
const bool kHDFixOtherPlayerTownQuickView = true;      // Fix.Crit.MpNotMeTownQV
const bool kHDFixRandomHeroRandomCreatures = true;     // Fix.Crit.RandHeroRandCreatures
const bool kHDFixReplayComputerSevenDaysLoss = true;   // Fix.Crit.ReplayTurn.AI7DaysExpireLose
const bool kHDFixRandomMapErrors = true;               // Fix.Crit.RMG.AnyUnknownErrors
const bool kHDFixScenarioMapTime = true;               // Fix.Crit.ScenarioMgr.MapTime
const bool kHDFixTavernRumors = true;                  // Fix.Crit.Tavern.Rumors
const bool kHDFixTextFiles = true;                     // Fix.Crit.TextFilesBugs
const bool kHDFixSpriteFrameDrawFaults = true;         // Fix.DefFrame.Draw.ExceptionHandlerOn
const bool kHDFixNoDiskFreeSpaceCheck = true;          // Fix.DiskFreeSpaceCheckOff
const bool kHDFixHighlightedText = true;               // Fix.Font.HighlightedText
const bool kHDFixFontNegativeShift = true;             // Fix.Font.NegativeShift
const bool kHDFixOverviewMultiDwelling = true;         // Fix.KingdomOverview.MultiDwelling
const bool kHDFixNoMissingArchiveException = true;     // Fix.LodNotFoundExeptionOff
const bool kHDFixStartingHeroInPrison = true;          // Fix.RMG.StartingHeroInPrison
// Misc.*, Sound.*, Sys.*.
const bool kHDMiscChecks = true;                       // Misc.Misc
const bool kHDRenameRandomMap = true;                  // Misc.RenameRandMap
const bool kHDAsyncSounds = true;                      // Sound.Async
const bool kHDStereoMusic44kHz = true;                 // Sound.Stereo44Music
const bool kHDMultipleInstances = true;                // Sys.MultiInstance
// UI.*: interface extensions. Some are bit sets.
const bool kHDCombatCursorShadowAlwaysOn = true;       // UI.CombatMgr.CursorShadowAlwaysOn
const i32 kHDAdventureScreenExtensions = 7;            // UI.Ext.AdvMgr
const i32 kHDArtifactMerchantExtensions = 3;           // UI.Ext.ArtMerchantDlg
const i32 kHDCombatScreenExtensions = 7;               // UI.Ext.CombatMgr
const bool kHDCombatOptionsExtensions = true;          // UI.Ext.CombatOptionsDlg
const bool kHDHeroWindowExtensions = true;             // UI.Ext.HeroDlg
const bool kHDLevelUpExtensions = true;                // UI.Ext.LvlUpDlg
const i32 kHDScenarioWindowExtensions = 1;             // UI.Ext.ScenarioMgr
const bool kHDSpellBookExtensions = true;              // UI.Ext.SpellBook
const bool kHDSpellScrollExtensions = true;            // UI.Ext.SpellScroll
const i32 kHDSwapWindowExtensions = 2;                 // UI.Ext.SwapMgr
const i32 kHDTextEditExtensions = 3;                   // UI.Ext.TextEditBox
const i32 kHDTownScreenExtensions = 3;                 // UI.Ext.TownMgr
const bool kHDTownPortalWindow = true;                 // UI.Ext.TownPortalDlg
const bool kHDDialogExtraFlags = true;                 // UI.HiRezCore.DlgExtraFlags
const bool kHDMainMenuSystemMenu = true;               // UI.MainMenu.ShowSysMenu
const bool kHDMapGrid = true;                          // UI.MapGrid
const bool kHDMessageBoxDoubleClick = true;            // UI.MsgBox.DblClickSelect
const bool kHDReplayOwnTurn = true;                    // UI.ReplayOwnTurn
const bool kHDShowTimer = true;                        // UI.ShowTimer
const bool kHDArtifactSuits = true;                    // UI.Suits

// Screens shorter than 664 rows have no room for some extensions: the
// adventure screen loses bit 2 (7 -> 5), the swap window drops to 1 and
// the combat screen loses bits 1 and 4 (7 -> 2).
const i32 kHDFullExtensionsHeight = 664;

inline i32 HDAdventureScreenExtensions(i32 screenHeight)
{
    return screenHeight < kHDFullExtensionsHeight
        ? kHDAdventureScreenExtensions & ~2 : kHDAdventureScreenExtensions;
}

inline i32 HDSwapWindowExtensions(i32 screenHeight)
{
    return screenHeight < kHDFullExtensionsHeight && kHDSwapWindowExtensions == 2
        ? 1 : kHDSwapWindowExtensions;
}

// The parts of the battle screen extensions.
enum {
    // The status line under the panel and the log of one-line messages it
    // shows. The combat log window, H and L are on every screen.
    HD_COMBAT_STATUS_LINE = 1,
    // Movement range on hover, the two-hex cursor shadow, tactics
    // click-select, the network confirmations and Q.
    HD_COMBAT_HOVER = 2,
    // The battle queue and the layouts that make room for it.
    HD_COMBAT_QUEUE = 4
};

inline i32 HDCombatScreenExtensions(i32 screenHeight)
{
    return screenHeight < kHDFullExtensionsHeight
        ? kHDCombatScreenExtensions & ~(1 | 4) : kHDCombatScreenExtensions;
}

#endif
