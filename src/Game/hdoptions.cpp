#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hdoptions.h"

#include "crashreport.h"
#include "hdtext.h"
#include "hdwindow.h"
#include "presenter.h"
#include "resourcemanager.h"
#include "scalers.h"
#include "screen.h"
#include "widget.h"

THDOptions gHDOptions;

// Without the HD data folder: the game as it always was.
THDOptions::THDOptions()
    : active(false),
      noMenuFilm(false),
      resolutionX(LAYOUT_WIDTH),
      resolutionY(LAYOUT_HEIGHT),
      hiRezCore(false),
      presentationMode(GRAPHICS_MODE_DIRECTDRAW),
      maximizedMode(false),
      fullscreenMinimize(false),
      windowScalingFilter(WINDOW_SCALING_2X_SHARPER),
      gdiScalingFilter(GDI_SCALING_2X_SHARPER),
      scalingThreads(SCALING_THREADS_AUTOMATIC),
      newTrue32(0),
      systemCursors(false),
      adventureMapThreads(MAP_THREADS_OFF),
      adventureMapShowFps(false),
      higherFps(HIGHER_FPS_OFF),
      dragMap(DRAG_MAP_OFF),
      clipCursor(CLIP_CURSOR_NEVER),
      darkTransitions(true),
      battleHighlightOnHover(false),
      battleLavaShadingWhite(false),
      scenarioFolders(false),
      townShowsAvailableCreatures(false),
      quickArmyManagementMode(QUICK_ARMY_SAME_CREATURE),
      recruitAutoSet(false),
      recruitAutoSetMax(false),
      tavernInviteHero(false),
      spaceAsEnter(false),
      capsAsEnter(false),
      townSpaceAsEnter(false),
      hdPlus(false),
      tournamentSaver(false),
      battleSaver(false),
      memoryMod(0),
      hackyHack(0),
      noCD(false),
      cpuIdleMode(CPU_IDLE_NEVER),
      preferencesInSettingsFile(false),
      useSingleCpuCore(false),
      unlockGogOverlay(false),
      fullCrashDump(false),
      newerSoundLibraries(false),
      debugInstanceCount(0),
      autoLobbyIn(false),
      skipMapMessages(false),
      battleQueue(false),
      battleHeroInfoAlways(false),
      quickCombat(false),
      windowX(0),
      windowY(0)
{
    memset(menuPlaces, 0, sizeof(menuPlaces));
}

namespace {
// The places of the values in the keys that hold several.
//
// Graphics.Resolution, whose 1 x 1 chooses no size.
enum { RESOLUTION_WIDTH, RESOLUTION_HEIGHT };
const i32 RESOLUTION_NOT_CHOSEN = 1;
// Window.Position.
enum { POSITION_X, POSITION_Y };
// NewLoadGameRect, and MainMenuItemsRects button after button.
enum { PLACE_X, PLACE_Y, PLACE_WIDTH, PLACE_HEIGHT, PLACE_VALUES };

// Graphics.OpenGL.Scaling: the filter follows from the copy of the game.
const i32 OPENGL_FILTER_NOT_CHOSEN = -1;

// Where an option's value comes from: the player's file, then the
// shipped defaults, then #common.ini, then the default given.
class TOptionSource {
public:
    TOptionSource(const THDIni& player, const THDIni& defaults, const THDIni& common)
        : m_player(player), m_defaults(defaults), m_common(common)
    {
    }

    i32 Number(const char* key, i32 fallback) const
    {
        const i32 common = m_common.GetInt(key, ONLY_VALUE, fallback);
        return m_player.GetInt(key, ONLY_VALUE, m_defaults.GetInt(key, ONLY_VALUE, common));
    }
    bool Flag(const char* key, bool fallback) const
    {
        return Number(key, fallback) != 0;
    }
    // Options read from the player's file alone.
    i32 PlayerNumber(const char* key, i32 index, i32 fallback) const
    {
        return m_player.GetInt(key, index, fallback);
    }
    const char* PlayerString(const char* key, const char* fallback) const
    {
        return m_player.GetString(key, ONLY_VALUE, fallback);
    }

private:
    const THDIni& m_player;
    const THDIni& m_defaults;
    const THDIni& m_common;
};

bool FileExists(const std::string& path)
{
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool FileBesideExecutable(const char* name)
{
    char path[MAX_PATH];
    const DWORD length = GetModuleFileNameA(NULL, path, sizeof(path));
    if (length == 0 || length >= sizeof(path))
        return false;
    std::string folder(path);
    folder.erase(folder.find_last_of('\\') + 1);
    return FileExists(folder + name);
}

// A copy of the game installed by Steam, whose own library sits beside
// the executable.
bool SteamCopy()
{
    return FileBesideExecutable("steam_api.dll") || FileBesideExecutable("HotA_Steam.dll");
}

// A copy of the game installed by GOG, whose game description sits beside
// the executable.
bool GogCopy()
{
    return FileBesideExecutable("goggame-1207658787.info");
}

// Graphics.Threads 0 means "not chosen": one thread a processor, at most
// TScalerThreads::MAX_THREADS, and at most 4 before Windows Vista. Any count
// is then held to at least one and to the processors there are.
i32 ScalingThreadCount(i32 setting)
{
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    i32 processors = static_cast<i32>(system.dwNumberOfProcessors);
    if (processors < 1)
        processors = 1;
    if (processors > TScalerThreads::MAX_THREADS)
        processors = TScalerThreads::MAX_THREADS;
    if (setting == SCALING_THREADS_AUTOMATIC) {
        const i32 mostBeforeVista = 4;
        setting = processors;
        if (!WindowsVistaOrLater() && setting > mostBeforeVista)
            setting = mostBeforeVista;
    }
    if (setting < 1)
        setting = 1;
    if (setting > processors)
        setting = processors;
    return setting;
}
}

void THDOptions::Load()
{
    char path[MAX_PATH];
    const DWORD length = GetModuleFileNameA(NULL, path, sizeof(path));
    if (length == 0 || length >= sizeof(path))
        return;
    char* name = strrchr(path, '\\');
    if (name)
        name[1] = '\0';
    else
        path[0] = '\0';
    const std::string folder = std::string(path) + "_HD3_Data";
    const DWORD attributes = GetFileAttributesA(folder.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        return;

    active = true;
    dataFolder = folder;
    THDIni defaults;
    THDIni common;
    LoadEdition(defaults, common);
    LoadOptions(defaults, common);
}

// The edition folder names the settings file. The game is the Complete
// edition (#com_en, sod.ini); "<#name>" on the command line, as HD's
// launcher passes it, picks another. A missing player's file is made
// from the shipped defaults, with the edition's language when it has one.
void THDOptions::LoadEdition(THDIni& defaults, THDIni& common)
{
    editionPack = "#com_en";
    const char* commandLine = GetCommandLineA();
    const char* open = strchr(commandLine, '<');
    const char* close = open ? strchr(open, '>') : NULL;
    if (close && close > open + 1)
        editionPack.assign(open + 1, close - open - 1);

    THDIni pack;
    pack.Load(DataPath(("Compability\\" + editionPack + "\\Pack.ini").c_str()).c_str());
    const std::string settingsName = pack.GetString("Settings", ONLY_VALUE, "sod.ini");
    const std::string settingsFolder = DataPath("Settings");
    defaults.Load((settingsFolder + "\\#default#" + settingsName).c_str());
    common.Load((settingsFolder + "\\#common.ini").c_str());

    m_settingsPath = settingsFolder + "\\" + settingsName;
    if (FileExists(m_settingsPath)) {
        m_settings.Load(m_settingsPath.c_str());
        return;
    }
    m_settings = defaults;
    const char* packLanguage = pack.GetString("Language", ONLY_VALUE, NULL);
    if (packLanguage)
        m_settings.SetString("Language", ONLY_VALUE, packLanguage);
    CreateDirectoryA(settingsFolder.c_str(), NULL);
    SaveSettings();
}

void THDOptions::LoadOptions(const THDIni& defaults, const THDIni& common)
{
    const TOptionSource source(m_settings, defaults, common);

    language = source.PlayerString("Language", "#en.ini");
    resolutionX = source.PlayerNumber("Graphics.Resolution", RESOLUTION_WIDTH,
                                      RESOLUTION_NOT_CHOSEN);
    resolutionY = source.PlayerNumber("Graphics.Resolution", RESOLUTION_HEIGHT,
                                      RESOLUTION_NOT_CHOSEN);
    hiRezCore = source.PlayerNumber("UI.HiRezCore", ONLY_VALUE, true) != 0;
    const i32 mode = source.Number("Graphics.v2.Mode", GRAPHICS_MODE_NOT_CHOSEN);
    if (mode >= 0 && mode < GRAPHICS_MODE_COUNT)
        presentationMode = static_cast<EGraphicsMode>(mode);
    else
        presentationMode = SteamCopy() ? GRAPHICS_MODE_OPENGL_32 : GRAPHICS_MODE_GDI_32_RESIZABLE;
    maximizedMode = source.Flag("Graphics.MaximizedMode", false);
    fullscreenMinimize = source.Flag("Graphics.Fullscreen.Minimize", false);
    windowScalingFilter = source.Number("Graphics.DD.Scaling", WINDOW_SCALING_2X_SHARPER);
    gdiScalingFilter = source.Number("Graphics.GDI.Scaling", GDI_SCALING_2X_SHARPER);
    LoadOpenGlOptions(source.Number("Graphics.OpenGL.Scaling", OPENGL_FILTER_NOT_CHOSEN));
    scalingThreads = source.Number("Graphics.Threads", SCALING_THREADS_AUTOMATIC);
    newTrue32 = source.Number("Graphics.NewTrue32", 0);
    systemCursors = source.Flag("Graphics.SystemCursors", true);
    adventureMapThreads = source.Number("Graphics.AdvMap.Threads", MAP_THREADS_PER_PROCESSOR);
    adventureMapShowFps = source.Flag("Graphics.AdvMap.ShowFPS", false);

    higherFps = source.PlayerNumber("UI.AdvMgr.HigherFPS", ONLY_VALUE, HIGHER_FPS_WHEN_FAST);
    dragMap = source.Number("UI.AdvMgr.DragMap", DRAG_MAP_ON);
    clipCursor = source.Number("UI.ClipCursor", CLIP_CURSOR_WHILE_CTRL);
    darkTransitions = source.Flag("UI.DarkTransitions", true);
    battleHighlightOnHover = source.Flag("UI.Battle.HighlightOnHover", false);
    battleLavaShadingWhite = source.Flag("UI.Battle.Highlight.Lava.White", true);
    scenarioFolders = source.Flag("UI.Ext.ScenarioMgr.Folders", true);
    townShowsAvailableCreatures = source.Flag("UI.Ext.TownMgr.AvailableInsteadGrowth", true);
    quickArmyManagementMode
        = source.Number("UI.QuickArmyManagementMode", QUICK_ARMY_SAME_CREATURE);
    recruitAutoSet = source.Flag("UI.RecruitDlg.AutoSet", true);
    recruitAutoSetMax = source.Flag("UI.RecruitDlg.AutoSet.Max", false);
    tavernInviteHero = source.Flag("UI.Tavern.InviteHero", false);
    spaceAsEnter = source.Flag("UI.SpaceAsEnter", true);
    capsAsEnter = source.Flag("UI.CapsAsEnter", false);
    townSpaceAsEnter = source.Flag("UI.Town.SpaceAsEnter", false);

    hdPlus = source.Flag("HD+", true);
    tournamentSaver = source.Flag("Misc.TournamentSaver", true);
    battleSaver = source.Flag("Misc.BattleSaver", true);
    memoryMod = source.Number("Memory.Mod", 0);
    hackyHack = source.Number("Hacky.Hack", 0);

    noCD = source.Flag("Sys.NoCD", true);
    cpuIdleMode = source.Number("Sys.CPU.SmartReduceUsage", CPU_IDLE_UNLESS_INPUT);
    preferencesInSettingsFile = source.Flag("Sys.WriteToIniInsteadRegistry", true);
    useSingleCpuCore = source.Flag("Sys.UseSingleCpuCore", false);
    unlockGogOverlay = source.Flag("Sys.UnlockGogOverlay", false);
    // The GOG Galaxy overlay draws only in an OpenGL window: a GOG copy
    // with the overlay unlocked is shown in the 32-bit OpenGL mode unless
    // the 16-bit one was chosen.
    if (unlockGogOverlay && GogCopy() && presentationMode != GRAPHICS_MODE_OPENGL
            && presentationMode != GRAPHICS_MODE_OPENGL_32)
        presentationMode = GRAPHICS_MODE_OPENGL_32;
    if (higherFps > HIGHER_FPS_ON) {
        const bool openGl = presentationMode == GRAPHICS_MODE_OPENGL
            || presentationMode == GRAPHICS_MODE_OPENGL_32;
        higherFps = openGl ? HIGHER_FPS_ON : HIGHER_FPS_WHEN_FAST;
    }
    fullCrashDump = source.Flag("Sys.FullDump", false);
    newerSoundLibraries = source.Flag("Sound.NewerLibraries", true);
    debugInstanceCount = source.PlayerNumber("Debug.Multi.Count", ONLY_VALUE, 0);
    autoLobbyIn = source.PlayerNumber("Sys.AutoLobbyIn", ONLY_VALUE, false) != 0;
    scalingThreads = ScalingThreadCount(scalingThreads);
    if (useSingleCpuCore) {
        adventureMapThreads = MAP_THREADS_OFF;
        scalingThreads = 1;
    }

    packs.clear();
    const i32 packCount = m_settings.ValueCount("Packs");
    for (i32 pack = 0; pack < packCount; ++pack) {
        const char* packName = m_settings.GetString("Packs", pack, NULL);
        if (packName)
            packs.push_back(packName);
    }

    skipMapMessages = source.Flag("UI.AdvMgr.SkipMapMsgs", true);
    battleQueue = source.Flag("UI.Battle.Queue", true);
    battleHeroInfoAlways = source.Flag("UI.Battle.ShowAlwaysHeroInfo", true);
    quickCombat = source.Flag("HD.QuickCombat", true);
    scenarioSettings.clear();
    const i32 settingCount = m_settings.ValueCount("UI.Ext.ScenarioMgr.Settings");
    for (i32 setting = 0; setting < settingCount; ++setting)
        scenarioSettings.push_back(m_settings.GetInt("UI.Ext.ScenarioMgr.Settings", setting, 0));
    windowX = source.PlayerNumber("Window.Position", POSITION_X, 0);
    windowY = source.PlayerNumber("Window.Position", POSITION_Y, 0);
    windowMonitor = source.PlayerString("Window.Monitor", "");
}

namespace {
// The names of the colour channels in the keys Graphics.OpenGL.Colors.*.
const char* const kOpenGlChannelNames[TOpenGlColors::CHANNEL_COUNT] = {
    "Rgb", "Red", "Green", "Blue"
};

std::string OpenGlKey(const char* name)
{
    return std::string("Graphics.OpenGL.") + name;
}

std::string OpenGlColorKey(i32 channel, const char* name)
{
    return OpenGlKey("Colors.") + kOpenGlChannelNames[channel] + name;
}

// How many thousandths make a whole.
const u32 THOUSANDTHS = 1000;

float FromThousandths(u32 value)
{
    return value > THOUSANDTHS
        ? 1.0f : static_cast<float>(value) / static_cast<float>(THOUSANDTHS);
}

i32 ToThousandths(float value)
{
    return static_cast<i32>(value * static_cast<float>(THOUSANDTHS) + 0.5f);
}

// Two thousandths in one number: the first in the low 16 bits.
const u32 FIRST_VALUE_MASK = 0xffff;
const i32 SECOND_VALUE_SHIFT = 16;

void SplitThousandths(i32 both, float& first, float& second)
{
    const u32 bits = static_cast<u32>(both);
    first = FromThousandths(bits & FIRST_VALUE_MASK);
    second = FromThousandths(bits >> SECOND_VALUE_SHIFT);
}

i32 JoinThousandths(float first, float second)
{
    return ToThousandths(first) | (ToThousandths(second) << SECOND_VALUE_SHIFT);
}

// The left and right end of a channel's levels, which only count when the
// left one is the smaller.
void ReadLevelEnds(const THDIni& settings, const std::string& key, float& left, float& right)
{
    SplitThousandths(settings.GetInt(key.c_str(), ONLY_VALUE,
                                     JoinThousandths(OPENGL_LEVEL_BLACK, OPENGL_LEVEL_FULL)),
                     left, right);
    if (left >= right) {
        left = OPENGL_LEVEL_BLACK;
        right = OPENGL_LEVEL_FULL;
    }
}
}

// filter is Graphics.OpenGL.Scaling, negative when the player has not
// chosen one; the choice made for them is written down at once.
void THDOptions::LoadOpenGlOptions(i32 filter)
{
    if (filter < 0) {
        filter = SteamCopy() ? OPENGL_FILTER_FSR : OPENGL_FILTER_HERMITE;
        SaveOpenGlOption("Scaling", filter);
    }
    openGl.filter = filter < OPENGL_FILTER_COUNT ? filter : OPENGL_FILTER_HERMITE;
    openGl.renderer
        = m_settings.GetInt(OpenGlKey("Renderer").c_str(), ONLY_VALUE, OPENGL_RENDERER_AUTO);
    if (openGl.renderer < OPENGL_RENDERER_AUTO || openGl.renderer > OPENGL_RENDERER_3)
        openGl.renderer = OPENGL_RENDERER_AUTO;
    openGl.useSingleWindow
        = m_settings.GetInt(OpenGlKey("UseSingleWindow").c_str(), ONLY_VALUE, OPENGL_WINDOW_CHILD);
    openGl.childResizeMode
        = m_settings.GetInt(OpenGlKey("ChildResizeMode").c_str(), ONLY_VALUE,
                            OPENGL_CHILD_SIZE_AUTO);
    openGl.keepAspect = m_settings.GetInt(OpenGlKey("Aspect").c_str(), ONLY_VALUE, true) != 0;
    openGl.vSync = m_settings.GetInt(OpenGlKey("VSync").c_str(), ONLY_VALUE, OPENGL_VSYNC_ON);
    openGl.benchmark = m_settings.GetInt(OpenGlKey("Benchmark").c_str(), ONLY_VALUE, false) != 0;
    openGl.showFps = m_settings.GetInt(OpenGlKey("ShowFPS").c_str(), ONLY_VALUE, false) != 0;

    TOpenGlColors& colors = openGl.colors;
    SplitThousandths(m_settings.GetInt(OpenGlKey("Colors.HueSat").c_str(), ONLY_VALUE,
                                       JoinThousandths(OPENGL_COLOR_NEUTRAL, OPENGL_COLOR_NEUTRAL)),
                     colors.hue, colors.saturation);
    for (i32 channel = 0; channel < TOpenGlColors::CHANNEL_COUNT; ++channel) {
        ReadLevelEnds(m_settings, OpenGlColorKey(channel, "Input"), colors.inputLeft[channel],
                      colors.inputRight[channel]);
        ReadLevelEnds(m_settings, OpenGlColorKey(channel, "Output"), colors.outputLeft[channel],
                      colors.outputRight[channel]);
        const i32 gamma = m_settings.GetInt(OpenGlColorKey(channel, "Gamma").c_str(), ONLY_VALUE,
                                            ToThousandths(OPENGL_COLOR_NEUTRAL));
        colors.gamma[channel] = gamma < 0 ? 0.0f : FromThousandths(static_cast<u32>(gamma));
    }
}

void THDOptions::SaveOpenGlOption(const char* name, i32 value)
{
    m_settings.SetInt(OpenGlKey(name).c_str(), ONLY_VALUE, value);
    SaveSettings();
}

void THDOptions::SaveOpenGlColors()
{
    const TOpenGlColors& colors = openGl.colors;
    m_settings.SetInt(OpenGlKey("Colors.HueSat").c_str(), ONLY_VALUE,
                      JoinThousandths(colors.hue, colors.saturation));
    for (i32 channel = 0; channel < TOpenGlColors::CHANNEL_COUNT; ++channel) {
        m_settings.SetInt(OpenGlColorKey(channel, "Input").c_str(), ONLY_VALUE,
                          JoinThousandths(colors.inputLeft[channel],
                                          colors.inputRight[channel]));
        m_settings.SetInt(OpenGlColorKey(channel, "Gamma").c_str(), ONLY_VALUE,
                          ToThousandths(colors.gamma[channel]));
        m_settings.SetInt(OpenGlColorKey(channel, "Output").c_str(), ONLY_VALUE,
                          JoinThousandths(colors.outputLeft[channel],
                                          colors.outputRight[channel]));
    }
    SaveSettings();
}

void THDOptions::SaveSettings() const
{
    if (active)
        m_settings.Save(m_settingsPath.c_str());
}

void THDOptions::ReloadSettings()
{
    if (active)
        m_settings.Load(m_settingsPath.c_str());
}

// MainMenuItemsRects has four numbers for each button; the names between
// them are free text.
void THDOptions::ReadMenuPlaces(const THDIni& pack)
{
    static const char buttons[] = "MainMenuItemsRects";
    static const char sign[] = "NewLoadGameRect";
    // No other number is a yes here.
    const i32 replaced = 1;
    if (pack.GetInt("ReplaceMainMenuItems", ONLY_VALUE, false) == replaced
        && pack.ValueCount(buttons) >= PLACE_VALUES * MENU_BUTTON_COUNT) {
        for (i32 item = 0; item < MENU_BUTTON_COUNT; ++item) {
            TMenuPlace& place = menuPlaces[item];
            place.x = pack.GetInt(buttons, PLACE_VALUES * item + PLACE_X, 0);
            place.y = pack.GetInt(buttons, PLACE_VALUES * item + PLACE_Y, 0);
            place.width = pack.GetInt(buttons, PLACE_VALUES * item + PLACE_WIDTH, 0);
            place.height = pack.GetInt(buttons, PLACE_VALUES * item + PLACE_HEIGHT, 0);
        }
    }
    if (pack.GetInt("ReplaceNewLoadGame", ONLY_VALUE, false) == replaced
        && pack.ValueCount(sign) >= PLACE_VALUES) {
        TMenuPlace& place = menuPlaces[MENU_NEW_LOAD_SIGN];
        place.x = pack.GetInt(sign, PLACE_X, 0);
        place.y = pack.GetInt(sign, PLACE_Y, 0);
        place.width = pack.GetInt(sign, PLACE_WIDTH, 0);
        place.height = pack.GetInt(sign, PLACE_HEIGHT, 0);
    }
    if (pack.GetInt("NotPlaySodCredits", ONLY_VALUE, false) != 0)
        noMenuFilm = true;
}

void PlaceMenuItem(widget* item, EMenuItem which)
{
    const THDOptions::TMenuPlace& place = gHDOptions.menuPlaces[which];
    if (!item || place.width <= 0 || place.height <= 0)
        return;
    item->x = static_cast<i16>(place.x);
    item->y = static_cast<i16>(place.y);
    item->width = static_cast<i16>(place.width);
    item->height = static_cast<i16>(place.height);
}

std::string THDOptions::DataPath(const char* relative) const
{
    return dataFolder + "\\" + relative;
}

void THDOptions::SetSkipMapMessages(bool skip)
{
    skipMapMessages = skip;
    m_settings.SetInt("UI.AdvMgr.SkipMapMsgs", ONLY_VALUE, skip);
    SaveSettings();
}

void THDOptions::SetBattleQueue(bool shown)
{
    battleQueue = shown;
    m_settings.SetInt("UI.Battle.Queue", ONLY_VALUE, shown);
    SaveSettings();
}

void THDOptions::SetBattleHeroInfoAlways(bool shown)
{
    battleHeroInfoAlways = shown;
    m_settings.SetInt("UI.Battle.ShowAlwaysHeroInfo", ONLY_VALUE, shown);
    SaveSettings();
}

void THDOptions::SetQuickCombat(bool on)
{
    quickCombat = on;
    m_settings.SetInt("HD.QuickCombat", ONLY_VALUE, on);
    SaveSettings();
}

// The list grows by one value when index is past its end.
void THDOptions::SetScenarioSetting(i32 index, i32 value)
{
    if (index < 0)
        return;
    if (index < static_cast<i32>(scenarioSettings.size()))
        scenarioSettings[index] = value;
    else
        scenarioSettings.push_back(value);
    m_settings.SetInt("UI.Ext.ScenarioMgr.Settings", index, value);
    SaveSettings();
}

void THDOptions::ReloadScenarioSettings()
{
    if (!active)
        return;
    ReloadSettings();
    scenarioSettings.clear();
    const i32 settingCount = m_settings.ValueCount("UI.Ext.ScenarioMgr.Settings");
    for (i32 setting = 0; setting < settingCount; ++setting)
        scenarioSettings.push_back(m_settings.GetInt("UI.Ext.ScenarioMgr.Settings", setting, 0));
}

void THDOptions::SetScenarioSettings(const std::vector<i32>& values)
{
    scenarioSettings = values;
    for (i32 index = 0; index < static_cast<i32>(values.size()); ++index)
        m_settings.SetInt("UI.Ext.ScenarioMgr.Settings", index, values[index]);
    SaveSettings();
}

void THDOptions::SetWindowPlace(i32 x, i32 y, const char* monitor)
{
    windowX = x;
    windowY = y;
    m_settings.SetInt("Window.Position", POSITION_X, x);
    m_settings.SetInt("Window.Position", POSITION_Y, y);
    if (monitor) {
        windowMonitor = monitor;
        m_settings.SetString("Window.Monitor", ONLY_VALUE, monitor);
    }
    SaveSettings();
}

namespace {
// A folder that lists its files in Files.ini when its listing comes back
// short has them registered from the list, present or not.
void AddResourceFolder(const std::string& folder)
{
    THDIni pack;
    if (pack.Load((folder + "\\Pack.ini").c_str()))
        gHDOptions.ReadMenuPlaces(pack);

    const i32 listed = ResourceManager::AddOverrideFolder(folder.c_str());
    THDIni files;
    if (!files.Load((folder + "\\Files.ini").c_str()))
        return;
    const i32 count = files.ValueCount("");
    if (count <= listed)
        return;
    for (i32 i = 0; i < count; ++i) {
        const char* fileName = files.GetString("", i, NULL);
        if (fileName)
            ResourceManager::AddOverrideFile(fileName, (folder + "\\" + fileName).c_str());
    }
}

bool RussianWindows()
{
    typedef LANGID(WINAPI * TLanguageQuery)();
    const TLanguageQuery userLanguage = reinterpret_cast<TLanguageQuery>(
        GetProcAddress(GetModuleHandleA("kernel32.dll"), "GetUserDefaultUILanguage"));
    return userLanguage && PRIMARYLANGID(userLanguage()) == LANG_RUSSIAN;
}

// The resource folders, the first one lowest:
//
//     Common                 HD's pictures, sprites, fonts and sounds
//     Lang\#xx               pictures with words in the HD language
//     Common\Fix.Cosmetic    corrected game art and sounds
//     Common\Rus.Fonts       game fonts with Cyrillic letters, for a
//                            Russian HD language or Windows
//     Compability\#com_en    the edition's own files
//     Packs\<name>           the player's packs, in the order of Packs
void AddResourceFolders()
{
    const THDOptions& options = gHDOptions;
    AddResourceFolder(options.DataPath("Common"));
    // The folder of "#en.ini" is "#en".
    std::string languageFolder = options.language;
    if (languageFolder.size() == sizeof("#en.ini") - 1)
        languageFolder.erase(sizeof("#en") - 1);
    AddResourceFolder(options.DataPath(("Lang\\" + languageFolder).c_str()));
    const std::string cosmetic = options.DataPath("Common\\Fix.Cosmetic");
    if (kHDFixCosmetic && FileExists(cosmetic))
        AddResourceFolder(cosmetic);
    const std::string russianFonts = options.DataPath("Common\\Rus.Fonts");
    if ((strnicmp(options.language.c_str(), "#ru", sizeof("#ru") - 1) == 0 || RussianWindows())
        && FileExists(russianFonts))
        AddResourceFolder(russianFonts);
    AddResourceFolder(options.DataPath(("Compability\\" + options.editionPack).c_str()));
    // This edition leaves out packs whose names begin SuperFix_Common.
    const size_t skippedLength = sizeof("SuperFix_Common") - 1;
    for (size_t pack = 0; pack < options.packs.size(); ++pack) {
        const std::string& packName = options.packs[pack];
        const std::string packFolder = options.DataPath(("Packs\\" + packName).c_str());
        if (FileExists(packFolder)
            && strnicmp(packName.c_str(), "SuperFix_Common", skippedLength) != 0)
            AddResourceFolder(packFolder);
    }
}

// The last processor of the system.
void UseSingleProcessor()
{
    DWORD processMask;
    DWORD systemMask;
    HANDLE process = GetCurrentProcess();
    if (!GetProcessAffinityMask(process, &processMask, &systemMask) || systemMask == 0)
        return;
    const DWORD highestProcessor = 0x80000000;
    DWORD last = highestProcessor;
    while (!(systemMask & last))
        last >>= 1;
    SetProcessAffinityMask(process, last);
}
}

void HDStartUp()
{
    if (!gHDOptions.active)
        return;
    if (gHDOptions.useSingleCpuCore)
        UseSingleProcessor();
    HDLoadTexts();
    HDInstallCrashReport();
    AddResourceFolders();
    ResourceManager::SetHDCorrections(true);
}

Bitmap816* HDRequiredPicture(const char* fileName)
{
    Bitmap816* picture = ResourceManager::LoadOverrideBitmap816(fileName);
    if (!picture) {
        const i32 roomForText = 64;
        char message[MAX_PATH + roomForText];
        sprintf(message, "File %.*s not found. Please, reinstall HoMM3 HD+.", MAX_PATH, fileName);
        MessageBoxA(NULL, message, "Error", MB_ICONHAND);
        exit(EXIT_SUCCESS);
    }
    return picture;
}
