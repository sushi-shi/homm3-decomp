#include "platform.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hdoptions.h"

#include "hdtext.h"
#include "language.h"
#include "misc.h"
#include "resourcemanager.h"
#include "screen.h"
#include "text_compare.h"
#include "widget.h"
#include "Platform/Folder.h"
#include "Platform/Notice.h"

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
      newTrue32(0),
      systemCursors(false),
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
      preferencesInSettingsFile(false),
      skipMapMessages(false),
      battleQueue(false),
      battleHeroInfoAlways(false),
      quickCombat(false),
      m_filter(OPENGL_FILTER_NONE)
{
    memset(menuPlaces, 0, sizeof(menuPlaces));
}

namespace {
// The places of the values in the keys that hold several.
//
// Graphics.Resolution, whose 1 x 1 chooses no size.
enum { RESOLUTION_WIDTH, RESOLUTION_HEIGHT };
const i32 RESOLUTION_NOT_CHOSEN = 1;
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

// Seen from the installed game, where the shop's own files lie.
bool SteamCopy()
{
    return platform::fileExists("steam_api.dll") || platform::fileExists("HotA_Steam.dll");
}
}

void THDOptions::Load(const char* commandLine)
{
    // The player's own folder of this name has only settings, which stay
    // when the edition itself is taken away.
    static const char folder[] = "_HD3_Data";
    if (!platform::fileExists((std::string(folder) + "\\Common").c_str()))
        return;
    active = true;
    dataFolder = folder;
    THDIni defaults;
    THDIni common;
    LoadEdition(commandLine, defaults, common);
    LoadOptions(defaults, common);
}

// The edition folder names the settings file. The game is the Complete
// edition (#com_en, sod.ini); "<#name>" on the command line, as HD's
// launcher passes it, picks another. A missing player's file is made
// from the shipped defaults, with the edition's language when it has one.
void THDOptions::LoadEdition(const char* commandLine, THDIni& defaults, THDIni& common)
{
    editionPack = "#com_en";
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
    if (platform::fileExists(m_settingsPath.c_str())) {
        m_settings.Load(m_settingsPath.c_str());
        return;
    }
    m_settings = defaults;
    const char* packLanguage = pack.GetString("Language", ONLY_VALUE, NULL);
    if (packLanguage)
        m_settings.SetString("Language", ONLY_VALUE, packLanguage);
    platform::playersFolder(settingsFolder.c_str());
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
    LoadScaling(source.Number("Graphics.DD.Scaling", WINDOW_SCALING_2X_SHARPER),
                source.Number("Graphics.GDI.Scaling", GDI_SCALING_2X_SHARPER),
                source.Number("Graphics.OpenGL.Scaling", OPENGL_FILTER_NOT_CHOSEN));
    newTrue32 = source.Number("Graphics.NewTrue32", 0);
    systemCursors = source.Flag("Graphics.SystemCursors", true);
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
    preferencesInSettingsFile = source.Flag("Sys.WriteToIniInsteadRegistry", true);
    if (higherFps > HIGHER_FPS_ON)
        higherFps = InOpenGlMode() ? HIGHER_FPS_ON : HIGHER_FPS_WHEN_FAST;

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
}

namespace {
// A filter that the player can step to, with the name they read.
struct TNamedFilter {
    platform::ScalingFilter filter;
    const char* name;
};
// The filters of Graphics.OpenGL.Scaling and of Graphics.GDI.Scaling.
const TNamedFilter kOpenGlFilters[OPENGL_FILTER_COUNT] = {
    { platform::scalingNearest, "None" },
    { platform::scalingLinear, "Linear" },
    { platform::scalingLinearSharpen, "Linear + Sharpen" },
    { platform::scalingHermite, "Hermite" },
    { platform::scalingCubic, "Cubic" },
    { platform::scalingLanczos, "Lanczos" },
    { platform::scalingBsaSharpen, "BSA + Sharpen" },
    { platform::scalingBsaRcas, "BSA + RCAS" },
    { platform::scalingFsr, "FSR" },
    { platform::scalingFsrHeroic, "FSR Heroic" },
    { platform::scalingFsrCustom, "Custom" }
};
const TNamedFilter kGdiFilters[GDI_SCALING_COUNT] = {
    { platform::scalingNearest, "None" },
    { platform::scalingSharper, "Linear Sharper" },
    { platform::scaling2xSharper, "Linear 2xSharper" },
    { platform::scalingLinearSharpen, "Linear + Sharpen" },
    { platform::scalingBsa2xSharper, "BSA 2xSharper" },
    { platform::scalingBsaSharpen, "BSA + Sharpen" },
    { platform::scalingNearest, "Custom" }
};
const platform::ScalingFilter kWindowFilters[WINDOW_SCALING_COUNT] = {
    platform::scalingLinear, platform::scalingSharper, platform::scaling2xSharper,
    platform::scaling3xSharper
};

i32 Within(i32 value, i32 count)
{
    return value < 0 ? 0 : value < count ? value : count - 1;
}

// The names of the colour channels in the keys Graphics.OpenGL.Colors.*.
const char* const kOpenGlChannelNames[platform::ScreenColors::channelCount] = {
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
                                     JoinThousandths(platform::levelBlack, platform::levelFull)),
                     left, right);
    if (left >= right) {
        left = platform::levelBlack;
        right = platform::levelFull;
    }
}
}

// openGlFilter is negative when the player has not chosen one; the choice
// made for them is written down at once.
void THDOptions::LoadScaling(i32 windowFilter, i32 gdiFilter, i32 openGlFilter)
{
    if (openGlFilter < 0) {
        openGlFilter = SteamCopy() ? OPENGL_FILTER_FSR : OPENGL_FILTER_HERMITE;
        m_settings.SetInt(OpenGlKey("Scaling").c_str(), ONLY_VALUE, openGlFilter);
        SaveSettings();
    }
    scaling = platform::Scaling();
    scaling.programs = ChoosesScaling();
    if (presentationMode == GRAPHICS_MODE_GDI_RESIZABLE) {
        scaling.filter = kWindowFilters[Within(windowFilter, WINDOW_SCALING_COUNT)];
    } else if (presentationMode == GRAPHICS_MODE_GDI_32_RESIZABLE) {
        m_filter = Within(gdiFilter, GDI_SCALING_COUNT);
        scaling.filter = kGdiFilters[m_filter].filter;
    }
    if (!InOpenGlMode())
        return;
    m_filter = openGlFilter < OPENGL_FILTER_COUNT ? openGlFilter : OPENGL_FILTER_HERMITE;
    scaling.filter = kOpenGlFilters[m_filter].filter;
    scaling.programLibrary = "HD_VGL2.dll";
    scaling.keepAspect = m_settings.GetInt(OpenGlKey("Aspect").c_str(), ONLY_VALUE, true) != 0;
    LoadScreenColors();
}

void THDOptions::LoadScreenColors()
{
    platform::ScreenColors& colors = scaling.colors;
    SplitThousandths(m_settings.GetInt(OpenGlKey("Colors.HueSat").c_str(), ONLY_VALUE,
                                       JoinThousandths(platform::colorNeutral,
                                                       platform::colorNeutral)),
                     colors.hue, colors.saturation);
    for (i32 channel = 0; channel < platform::ScreenColors::channelCount; ++channel) {
        ReadLevelEnds(m_settings, OpenGlColorKey(channel, "Input"), colors.inputLeft[channel],
                      colors.inputRight[channel]);
        ReadLevelEnds(m_settings, OpenGlColorKey(channel, "Output"), colors.outputLeft[channel],
                      colors.outputRight[channel]);
        const i32 gamma = m_settings.GetInt(OpenGlColorKey(channel, "Gamma").c_str(), ONLY_VALUE,
                                            ToThousandths(platform::colorNeutral));
        colors.gamma[channel] = gamma < 0 ? 0.0f : FromThousandths(static_cast<u32>(gamma));
    }
}

const char* THDOptions::StepScaling(i32 step)
{
    const bool openGl = InOpenGlMode();
    const TNamedFilter* const filters = openGl ? kOpenGlFilters : kGdiFilters;
    const i32 count = openGl ? OPENGL_FILTER_COUNT : GDI_SCALING_COUNT;
    i32 filter = m_filter;
    do {
        filter = (filter + step + count) % count;
    } while (filter != m_filter && !platform::hasScaling(filters[filter].filter));
    m_filter = filter;
    scaling.filter = filters[filter].filter;
    platform::setScaling(scaling);
    if (openGl) {
        m_settings.SetInt(OpenGlKey("Scaling").c_str(), ONLY_VALUE, filter);
        SaveSettings();
    }
    return filters[filter].name;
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

// Whatever the case of the letters.
bool StartsWith(const std::string& text, const char* start)
{
    return compareIgnoringCase(text.substr(0, strlen(start)).c_str(), start) == 0;
}

// The resource folders, the first one lowest:
//
//     Common                 HD's pictures, sprites, fonts and sounds
//     Lang\#xx               pictures with words in the HD language
//     Common\Fix.Cosmetic    corrected game art and sounds
//     Common\Rus.Fonts       game fonts with Cyrillic letters, for a
//                            Russian HD language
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
    if (kHDFixCosmetic && platform::fileExists(cosmetic.c_str()))
        AddResourceFolder(cosmetic);
    const std::string russianFonts = options.DataPath("Common\\Rus.Fonts");
    if (StartsWith(options.language, "#ru") && platform::fileExists(russianFonts.c_str()))
        AddResourceFolder(russianFonts);
    AddResourceFolder(options.DataPath(("Compability\\" + options.editionPack).c_str()));
    // This edition leaves out packs whose names begin SuperFix_Common.
    for (size_t pack = 0; pack < options.packs.size(); ++pack) {
        const std::string& packName = options.packs[pack];
        const std::string packFolder = options.DataPath(("Packs\\" + packName).c_str());
        if (platform::fileExists(packFolder.c_str()) && !StartsWith(packName, "SuperFix_Common"))
            AddResourceFolder(packFolder);
    }
}

enum { QUEUE_BUTTONS = 7 };

std::string QueueButtonName(const char* start, i32 which)
{
    char name[16];
    snprintf(name, sizeof(name), "%s%dq.def", start, which + 1);
    return name;
}

void NameQueueButtons()
{
    for (i32 which = 0; which < QUEUE_BUTTONS; ++which) {
        const char* path = ResourceManager::FindOverrideFile(QueueButtonName("icm00", which).c_str());
        if (path)
            ResourceManager::AddOverrideFile(QueueButtonName("hdcm00", which).c_str(), std::string(path).c_str());
    }
}
}

std::string HDQueueButton(i32 which)
{
    const std::string own = QueueButtonName("hdcm00", which);
    return ResourceManager::FindOverrideFile(own.c_str()) ? own : QueueButtonName("icm00", which);
}

void HDStartUp()
{
    if (!gHDOptions.active)
        return;
    HDLoadTexts();
    AddResourceFolders();
    NameQueueButtons();
    ResourceManager::SetHDCorrections(true);
}

Bitmap816* HDRequiredPicture(const char* fileName)
{
    Bitmap816* picture = ResourceManager::LoadOverrideBitmap816(fileName);
    if (!picture) {
        const std::string message =
            format_string(language::Tr("hd.error.file_missing"), fileName);
        platform::showNotice(NULL, message.c_str(), language::Tr("hd.error.title"),
                             platform::noticeError);
        exit(EXIT_SUCCESS);
    }
    return picture;
}
