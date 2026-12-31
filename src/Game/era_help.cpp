// The help window with F1, "ERA_HelpDialog.era".
//
//   (8,6)                                                                      (791,65)
//     [ mod              ] | [ Creatures ] [ Artifacts        ] [ Heroes  ]
//     [ search        ] x  | [ Spells    ] [ Secondary skills ] [ Hotkeys ]
//     ---------------------+-----------------------------------------------
//     [ category       ] / | an article of a mod with a slider, or
//     [ category       ] | | Sort: [ID v] x  Movement: [Any v]  Attack: [Any v]
//     [ ...            ] | | [All] [1] [2] ... [7]   57 / 146 results
//                        | |  +-----+ +-----+ +-----+
//                        | |  | pic | | pic | | pic |  ...
//                        \ |  | name| | name| | name|
//     ---------------------+-----------------------------------------------
//     [?]                  | [ hint of the thing under the mouse       ] [ok]
//   (8,561)                                                                    (791,593)
#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "csprite.h"
#include "font.h"
#include "game.h"
#include "global.h"
#include "herotraits.h"
#include "inputmgr.h"
#include "modpicture.h"
#include "smackmgr.h"
#include "text.h"
#include "text_compare.h"
#include "textntry.h"
#include "textscroller.h"
#include "era.h"
#include "era_none.h"
#include "era_help.h"
#include "era_help_objects.h"
#include "era_language.h"
#include "era_menu_list.h"
#include "era_panels.h"

#include <algorithm>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <map>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <vector>

namespace Era {
namespace {
const char Small[] = "smalfont.fnt";
const char Medium[] = "medfont.fnt";
const unsigned Middle = font::CENTER_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
const unsigned LeftMiddle = font::LEFT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;
const unsigned RightMiddle = font::RIGHT_JUSTIFIED | font::VERT_CENTER_JUSTIFIED;

int g_town = eTownNeutral;
const heroWindow* g_quickTown;
bool g_open;

std::string lower(std::string text)
{
    for (int i = 0; i < text.size(); ++i)
        text[i] = static_cast<char>(tolower(static_cast<unsigned char>(text[i])));
    return text;
}

// ParseInt (0x1000c120) rejects a partial number and overflow. An
// invalid button target must not open the first entry in its catalogue.
int parseHelpId(const std::string& text)
{
    const char* first = text.c_str();
    char* end;
    errno = 0;
    const long number = strtol(first, &end, 10);
    return first == end || *end || errno == ERANGE || number < 0 || number > INT_MAX ? -1 : int(number);
}
}

// SearchObjectId (0x1002cdd0), MatchesWords (0x1002cf40) and
// SearchPanel::Rebuild (0x1002e0a0). Ctrl+F starts with every title.
HelpQuery::HelpQuery(const std::string& query) : m_number(-1)
{
    unsigned at = 0;
    while (at < query.size()) {
        if (isspace(static_cast<unsigned char>(query[at]))) {
            ++at;
            continue;
        }
        const unsigned start = at;
        while (at < query.size() && !isspace(static_cast<unsigned char>(query[at])))
            ++at;
        m_words.push_back(lower(query.substr(start, at - start)));
    }
    if (m_words.size() == 1 && m_words[0].find_first_not_of("0123456789") == std::string::npos)
        m_number = parseHelpId(m_words[0]);
}

bool HelpQuery::matches(const std::string& title, int id) const
{
    if (m_number >= 0 && m_number == id)
        return true;
    const std::string folded = lower(title);
    for (unsigned i = 0; i < m_words.size(); ++i)
        if (folded.find(m_words[i]) == std::string::npos)
            return false;
    return true;
}

namespace {

// ---- what the mods write ----

enum {
    Everywhere = -1, AdventureContext = 1, HeroContext, TownContext, BattleContext, MenuContext, OtherContext,
    Contexts = OtherContext, MissingInRow = 32, MostArticles = 4096
};
// The list beside the hotkeys has these two rows before those of the contexts.
enum { AllContexts, EverywhereRow };
// "tpthchk.def" marks what cannot be had, and the first frame of "SECSK32.def" and "itpa.def" is empty.
enum { EmptyFrame = 0, CrossFrame = 1 };

struct Hotkey {
    int mod, context;
    std::string keys, name, text;
};

// A picture, button or text at a place of its own on an article.
struct Thing {
    enum Kind { Picture, Button, Text };
    Kind kind;
    std::string value, action;
    int x, y, w, h, frame, depth;
};

struct Article {
    std::string name, text;
    std::vector<Thing> things;
    bool keys;              // the list of the mod's hotkeys
};

struct ModHelp {
    std::string folder;     // in lower case, as in the texts
    std::string name;
    std::vector<Article> articles;
};

// A word in the files of the mods, or a number.
int contextOf(const std::string& place)
{
    // ParseHotkeyContext (0x1003194B) reads "none" as zero. The lists,
    // FocusHotkey and the previews group it under Other (0x10008FB1).
    static const struct { const char* name; int context; } words[] = {
        { "all", Everywhere }, { "any", Everywhere }, { "global", Everywhere }, { "everywhere", Everywhere },
        { "none", OtherContext }, { "adv_map", AdventureContext }, { "adv_map_dlg", AdventureContext },
        { "adventure", AdventureContext }, { "map", AdventureContext },
        { "hero", HeroContext }, { "hero_dlg", HeroContext },
        { "town", TownContext }, { "town_dlg", TownContext }, { "city", TownContext }, { "combat", BattleContext },
        { "combat_dlg", BattleContext }, { "battle", BattleContext }, { "main_menu", MenuContext },
        { "main_menu_dlg", MenuContext }, { "menu", MenuContext }
    };
    if (!hasModText(place))
        return OtherContext;
    const std::string word = lower(modText(place));
    for (int i = 0; i < sizeof(words) / sizeof(words[0]); ++i)
        if (word == words[i].name)
            return words[i].context;
    char* end;
    const long number = strtol(word.c_str(), &end, 10);
    if (*end || (number != Everywhere && (number < AdventureContext || number > Contexts)))
        return OtherContext;
    return int(number);
}

std::string contextName(int context)
{
    return helpText(context == Everywhere ? "contexts.everywhere" : ("contexts." + numberText(context)).c_str());
}

void readKeys(const std::string& list, int mod, std::vector<Hotkey>& keys)
{
    // ReadHotkeyRecords (0x10031dd0) also reads the singular field in
    // old documents. A blank key counts towards the gap of 32 records.
    for (int i = 0, missing = 0; missing < MissingInRow && i < MostArticles; ++i) {
        const std::string place = list + "." + numberText(i);
        const char* binding = findModText(place + ".keys");
        if (!binding)
            binding = findModText(place + ".key");
        if (!binding || !*binding) {
            ++missing;
            continue;
        }
        missing = 0;
        Hotkey key;
        key.mod = mod;
        key.context = contextOf(place + ".type");
        key.keys = richText(binding);
        key.name = hasModText(place + ".name") ? richText(modText(place + ".name")) : std::string();
        key.text = hasModText(place + ".description") ? richText(modText(place + ".description")) : std::string();
        keys.push_back(key);
    }
}

struct DeeperThing {
    bool operator()(const Thing& a, const Thing& b) const { return a.depth < b.depth; }
};

void readThings(const std::string& article, Article& into)
{
    for (int i = 0; i < MostArticles && hasModText(article + ".objects." + numberText(i) + ".kind"); ++i) {
        const std::string place = article + ".objects." + numberText(i);
        const std::string kind = lower(modText(place + ".kind"));
        Thing made;
        made.value = hasModText(place + ".value") ? modText(place + ".value") : "";
        if (kind == "text" && !modNumber(place + ".overlay", false)) {
            into.text += (into.text.empty() ? "" : "\n") + richText(made.value);
            continue;
        }
        if (kind == "text") {
            made.kind = Thing::Text;
        } else if (kind == "image") {
            made.kind = Thing::Picture;
        } else if (kind == "button" || kind == "link" || kind == "erm" || kind == "ermfunction") {
            made.kind = Thing::Button;
            // Only buttons have actions. The original also adds the
            // prefix to a bare script name before dispatch (0x1003cd20).
            if (hasModText(place + ".action"))
                made.action = modText(place + ".action");
            if ((kind == "erm" || kind == "ermfunction") && !made.action.empty() && made.action.compare(0, 4, "erm:"))
                made.action = "erm:" + made.action;
        } else {
            report(("The help knows no object of the kind \"" + kind + "\" at " + place).c_str());
            continue;
        }
        made.x = max(8, modNumber(place + ".x", 0));
        made.y = max(8, modNumber(place + ".y", 0));
        made.w = modNumber(place + ".width", 0);
        made.h = modNumber(place + ".height", 0);
        made.frame = modNumber(place + ".frame", 0);
        made.depth = modNumber(place + ".zOrder", 0);
        into.things.push_back(made);
    }
    std::stable_sort(into.things.begin(), into.things.end(), DeeperThing());
}

// ERA_HelpDialog.era 0x10032db0 and 0x10030b20 enumerate the plugin
// directories in each active mod. ERA 2.306 ships the following files with
// extensions .era, .dll or .bin. Only their names are needed here. In the
// port the plugins are built into the game, so the resource package has
// no EraPlugins folders.
const char* const s_wogFiles[] = {
    "artefact merchant fix.dll",
    "Assembly_MainPlugin.era",
    "buttons.era",
    "Combat_BattleReplay.era",
    "credits_unlink.dll",
    "ERA_DwellingsExtender.era",
    "ERA_HelpDialog.era",
    "ERA_JsonOverrides.era",
    "ERA_LocaleManager.era",
    "ERA_RuntimeServices.era",
    "ERA_SystemOptionsExtension.era",
    "erm_hooker.era",
    "Extended Object Limits.era",
    "game bug fixes extended.dll",
    "Interface_EnhancedCreatureInformation.era",
    "Interface_MainMenuAPI.era",
    "Objects_CommonHotaObjectsPack.era",
    "Objects_CreatureBanksExtender.era",
    "Objects_WoGObjectsExtender.era",
    "pandora's api.era",
    "quest dialog.era",
    "receiver pa.era",
    "receiver qu.era",
    "RMG_CustomizeObjectProperties.era",
    "wog native dialogs.era",
    "wog patcherizer.era",
    "XXL.era",
    NULL
};

const char* const s_wogPatches[] = {
    "ai sod radius.bin",
    "dl buttons fix.bin",
    "enable next hero button.bin",
    "enable town info.bin",
    "fix erm ca b2 command.bin",
    "fix erm check syntax.bin",
    "fix erm ss a command.bin",
    "fix erm tr r roads.bin",
    "fix towers damage.bin",
    "mp3 44khz patch.bin",
    "no erm he f redraw.bin",
    "no erm ow r redraw.bin",
    "no erm scripts turning off.bin",
    "no hota maps.bin",
    "no memory and hdd checks.bin",
    "no multiplayer notes.bin",
    "remove black screens.bin",
    "restore advmap quick stats panel switching.bin",
    "skeleton transformer fix.bin",
    "view mage guild without spellbook.bin",
    "zvslib.bin",
    NULL
};

const char* const s_queueFiles[] = {
    "H3.ERA.BattleQueue.dll",
    NULL
};

const char* const s_spellsFiles[] = {
    "Spells_Description.era",
    NULL
};

const char* const s_gemFiles[] = {
    "ArchBugFixes.era",
    "ArtGuard.dll",
    "BattleSpellsPanel.dll",
    "ChooseAttack.dll",
    "DimensionDoorFix.dll",
    "Gameplay_GameplayEnhancementPlugin.era",
    "H3.RMGDescription.dll",
    "Interface_ArtifactsQuickSwitching.era",
    "prima.dll",
    "remove theoretical battle ai vs ai.dll",
    NULL
};

const char* const s_gemPatches[] = {
    "accumulate_8lv_creatures.bin",
    "accumulate_santagremlins_creatures.bin",
    "draw soils.bin",
    "StartArmyAllSlots.bin",
    NULL
};

const char* const s_trainerFiles[] = {
    "TrainerX Native.era",
    NULL
};

const char* const s_skillsFiles[] = {
    "10SSkills.dll",
    NULL
};

const char* const s_humanAIFiles[] = {
    "HumanAI.era",
    NULL
};

const char* const s_classesFiles[] = {
    "Combat_BallisticsIncreasesShootingRange.dll",
    "Combat_LeadershipDecreasesFactionsNum.dll",
    "heroesStartingParameters.era",
    "NewSpells.dll",
    "remove theoretical battle ai vs ai.dll",
    NULL
};

const char* const s_wallpaperFiles[] = {
    "randomskin.era",
    NULL
};

struct ReleasedPlugins {
    const char* folder;
    const char* module;
    const char* const* files[3];
};

// Mod order in default_mod_list.txt, with Advanced Classes by priority.
const ReleasedPlugins s_plugins[] = {
    { "wog", NULL, { s_wogFiles, s_wogPatches, NULL } },
    { "battlequeue", NULL, { s_queueFiles, NULL, NULL } },
    { "spells description", NULL, { s_spellsFiles, NULL, NULL } },
    { "game enhancement mod", "gem_settings", { s_gemFiles, s_gemPatches, NULL } },
    { "trainerx", "development_editor", { s_trainerFiles, NULL, NULL } },
    { "10sskills", "ten_skills", { s_skillsFiles, NULL, NULL } },
    { "amer_humanai", "strategy", { s_humanAIFiles, NULL, NULL } },
    { "advanced classes mod", "advanced_classes", { s_classesFiles, NULL, NULL } },
    { "random wallpaper", "random_wallpaper", { s_wallpaperFiles, NULL, NULL } }
};

bool byFilename(const std::string& a, const std::string& b)
{
    return compareIgnoringCase(a.c_str(), b.c_str()) < 0;
}

// Authored notes explain real filenames. FindPluginNote (0x10030740)
// prefers a complete relative path, then the first bare filename.
typedef std::map<std::string, std::string> PluginNotes;

void readPluginNotes(const std::string& folder, PluginNotes& notes)
{
    const std::string base = "help." + folder + ".plugins.";
    for (int i = 0, missing = 0; missing < MissingInRow && i < MostArticles; ++i) {
        const std::string place = base + numberText(i);
        const char* file = findModText(place + ".file");
        if (!file || !*file) {
            ++missing;
            continue;
        }
        missing = 0;
        std::string path = lower(file);
        std::replace(path.begin(), path.end(), '\\', '/');
        if (notes.find(path) != notes.end())
            continue;
        std::string& note = notes[path];
        const char* name = findModText(place + ".name");
        const char* description = findModText(place + ".description");
        if (name && *name)
            note += "\n  " + richText(name);
        if (description && *description)
            note += "\n  " + richText(description);
    }
}

// Extra mods can still have their own plugin directories. Only the names
// are used, grouped in the same order as the released plugins.
std::string pluginFiles(const std::string& folder, const ReleasedPlugins* group)
{
    static const char* const dirs[] = { "EraPlugins", "EraPlugins/AfterWog", "EraPlugins/BeforeWog" };
    std::string text;
    PluginNotes notes;
    for (int i = 0; i < sizeof(dirs) / sizeof(dirs[0]); ++i) {
        std::vector<std::string> names;
        if (group) {
            for (const char* const* file = group->files[i]; file && *file; ++file)
                names.push_back(*file);
        } else {
            names = pluginNames(folder, dirs[i]);
            std::sort(names.begin(), names.end(), byFilename);
        }
        if (names.empty())
            continue;
        if (text.empty())
            readPluginNotes(folder, notes);
        else
            text += "\n\n";
        text += std::string("{") + dirs[i] + ":}";
        for (int j = 0; j < names.size(); ++j) {
            text += "\n- " + names[j];
            if (notes.empty())
                continue;
            PluginNotes::const_iterator note = notes.find(lower(std::string(dirs[i]) + "/" + names[j]));
            if (note == notes.end())
                note = notes.find(lower(names[j]));
            if (note != notes.end())
                text += note->second;
        }
    }
    return text;
}

struct Library {
    std::vector<ModHelp> mods;
    std::vector<Hotkey> keys;

    void read(const std::string& folder, const std::string& plugins = std::string())
    {
        const std::string place = "help." + folder;
        ModHelp mod;
        mod.folder = folder;
        mod.name = hasModText(place + ".name") ? richText(modText(place + ".name")) : folder;
        Article made;
        made.keys = false;
        if (hasModText(place + ".description")) {
            made.name = helpText("ui.overview");
            made.text = richText(modText(place + ".description"));
            mod.articles.push_back(made);
        }
        for (int i = 0, missing = 0; missing < MissingInRow && i < MostArticles; ++i) {
            const std::string article = place + ".categories." + numberText(i);
            const bool named = hasModText(article + ".name"), written = hasModText(article + ".content");
            if (!named && !written && !hasModText(article + ".objects.0.kind")) {
                ++missing;
                continue;
            }
            missing = 0;
            made.name = named ? richText(modText(article + ".name")) : numberText(i);
            made.text = written ? richText(modText(article + ".content")) : std::string();
            made.things.clear();
            readThings(article, made);
            mod.articles.push_back(made);
        }
        const unsigned before = keys.size();
        readKeys(place + ".hotkeys", mods.size(), keys);
        if (keys.size() == before)
            readKeys(place + ".categories.hotkeys.content", mods.size(), keys);
        if (keys.size() > before) {
            made.name = hasModText(place + ".hotkeys.name") ? richText(modText(place + ".hotkeys.name")) : helpText("ui.hotkeys");
            made.text = "";
            made.things.clear();
            made.keys = true;
            mod.articles.push_back(made);
        }
        // ModInformation::ModInformation (0x10034850) appends the file
        // list after Hotkeys. It can be a mod's only article.
        if (!plugins.empty()) {
            made.name = helpText("ui.plugins");
            made.text = helpText("ui.plugins_intro") + "\n\n" + plugins;
            made.things.clear();
            made.keys = false;
            mod.articles.push_back(made);
        }
        if (!mod.articles.empty())
            mods.push_back(mod);
    }

    // The help itself first, the game last. The texts about the HD mod belong to a program
    // that the port does without.
    Library()
    {
        read("era help");
        std::vector<std::string> folders = installedMods();
        unsigned i;
        for (i = 0; i < folders.size(); ++i)
            folders[i] = lower(folders[i]);
        for (i = 0; i < sizeof(s_plugins) / sizeof(s_plugins[0]); ++i) {
            const ReleasedPlugins& group = s_plugins[i];
            std::vector<std::string>::iterator found = std::find(folders.begin(), folders.end(), group.folder);
            if (found == folders.end())
                continue;
            if (!group.module || chosenModule(group.module) >= 0)
                read(*found, pluginFiles(*found, &group));
            folders.erase(found);
        }
        for (i = 0; i < folders.size(); ++i)
            read(folders[i], pluginFiles(folders[i], NULL));
        read("heroes iii");
    }
};

// ---- windows that belong to the help ----

//   +----------------------------------+  620 x 540
//   |            User guide            |
//   |  text                          / |
//   |                                \ |
//   |                             [ok] |
//   +----------------------------------+
class GuideWindow : public PanelWindow {
    enum { Close = 1 };

protected:
    virtual void build()
    {
        label(16, 12, 588, 28, helpText("ui.guide"), "bigfont.fnt", font::PRIMARY_DIM, Middle);
        plate(width - 83, height - 49, 66, 32, "Box64x30.pcx");
        pressable(width - 82, height - 48, 64, 30, "iOkay.def", "", Small, font::PRIMARY)
            .does(Close).key(KEYCODE_ENTER).key(KEYCODE_ESCAPE).key(KEYCODE_F1);
    }
    virtual void act(int, int) { leave(0); }

public:
    GuideWindow() : PanelWindow(-1, -1, 620, 540)
    {
        append(articleText(helpText("guide.content").c_str(), 16, 48, 574, 432));
        ready();
    }
};

//   +----------------------------------+  560 wide, up to 520 high
//   |  +----------------------------+  |
//   |  |            F2              |  |
//   |  +----------------------------+  |
//   |           name of the key        |
//   |            mod / context         |
//   |  ------------------------------  |
//   |  text                            |
//   +----------------------------------+
class KeyPreview : public PanelWindow {
    enum { Width = 560, Most = 520 };
    std::vector<Part> m_fixed;

protected:
    virtual void build() { m_parts = m_fixed; }
    virtual void act(int, int) {}

public:
    KeyPreview(const Hotkey& key, const std::string& mod) : PanelWindow(0, 0, Width, Most)
    {
        const int keys = max(36, textHeight("bigfont.fnt", key.keys, 500));
        outline(18, 18, 524, keys + 16, LineColor);
        outline(19, 19, 522, keys + 14, DarkColor);
        label(30, 26, 500, keys, key.keys, "bigfont.fnt", font::PRIMARY_DIM, Middle);
        int y = keys + 46;
        const int name = max(26, textHeight(Medium, key.name, 524));
        label(18, y, 524, name, key.name, Medium, font::WHITE, Middle);
        y += name + 6;
        const std::string source = mod + " / " + contextName(key.context);
        const int line = textHeight(Small, source, 524);
        label(18, y, 524, line, source, Small, font::PRIMARY_DIM, Middle);
        // ShowHotkeyPreview (0x10009e50) measures the body with room
        // for its slider, then leaves seven pixels around the rule.
        y += line + 14;
        const int need = key.text.empty() ? 0 : textHeight(Medium, key.text, 506);
        const int room = max(0, min(need, Most - 18 - y));
        if (room) {
            outline(18, y - 7, 524, 1, TableColor);
            if (need <= room)
                label(18, y, 524, room, key.text, Medium, font::PRIMARY);
            else
                append(articleText(key.text.c_str(), 18, y, 524, room));
        }
        height = y + room + 18;
        CenterWindow();
        m_fixed = m_parts;
        ready();
    }
};

// ---- the window ----

enum { ModsPage = 100, KeysPage = 101, SearchPage = 0 };

enum { SortName, SortId, SortOther };

struct PageState {
    enum { Any = 0 };   // a category, level or filter that leaves nothing out
    int category, categoryTop, levels, sort, row, facets[HelpObject::Facets];
    int framed;   // the search result, until the category changes
    PageState() : category(Any), categoryTop(NotSet), levels(Any), sort(SortId), row(0), framed(-1)
    {
        facets[0] = facets[1] = Any;
    }

    // RefreshCategories (0x10029320) counts the same filtered objects
    // as the grid, with each button's category in place of the active one.
    bool includes(const HelpObject& one, int group) const
    {
        if (group && (group > 32 || !(one.categories >> (group - 1) & 1)))
            return false;
        if (levels && (unsigned(one.level) >= 32 || !(levels >> one.level & 1)))
            return false;
        return (!facets[0] || one.facets[0] == facets[0]) && (!facets[1] || one.facets[1] == facets[1]);
    }
};

struct Found {
    int page, id;       // an object of the page, an article, or a hotkey
    int mod;
    std::string title;
};

struct ObjectOrder {
    int table, sort;
    ObjectOrder(int page, int by) : table(page), sort(by) {}
    static int names(const HelpObject& a, const HelpObject& b) { return compareIgnoringCase(a.name.c_str(), b.name.c_str()); }
    bool operator()(const HelpObject& a, const HelpObject& b) const
    {
        if (sort == SortOther) {
            if (table == HelpCreatures) {
                if (a.town != b.town)
                    return a.town < b.town;
                if (a.level != b.level)
                    return a.level < b.level;
                return a.id < b.id;
            }
            const int first = table == HelpSpells ? a.level : a.facets[0], second = table == HelpSpells ? b.level : b.facets[0];
            if (first != second)
                return first < second;
        }
        const int order = sort == SortId ? 0 : names(a, b);
        return order ? order < 0 : a.id < b.id;
    }
};

class HelpWindow : public PanelWindow {
    enum {
        Width = LAYOUT_WIDTH, Height = LAYOUT_HEIGHT, ContentX = 250, ContentY = 72, ContentW = 542, ContentH = 482, FieldId = 100,
        CategoryPitch = 40, CategoryRows = 11, KeyRows = 19, KeyPitch = 24, ResultRows = 12, ResultPitch = 36,
        GridX = 258, GridY = 136, GridW = 508, GridH = 412, Levels = 8
    };
    enum Action {
        Close = 1, Guide, ChooseMod, OpenPage, ClearSearch, Category, AnyLevel, Level, ChooseSort, ChooseFacet, Reset, OpenObject,
        OpenResult, UseThing
    };
    enum { LeftList = 1, RightList };

    Library m_library;
    std::map<int, PageState> m_states;
    std::map<std::string, int> m_articles;     // the open article of each mod
    int m_page, m_back;                        // m_back: the page before the search
    int m_mod;                                 // -1 until a page needs the mod list
    int m_context;                             // of the hotkeys: 0 for all, 1 for everywhere, then 1 to 6
    int m_keyTop;
    std::string m_hint;
    int m_scope;                               // of the search: 0 for all, else a page
    std::string m_query, m_resultQuery;
    std::vector<Found> m_index, m_results;
    int m_result, m_firstResult;
    std::vector<HelpObject> m_objects;         // of the page, those that pass the filters
    int m_target;                              // object or key to scroll to on the first draw
    bool m_keepsPage;

    PanelSlider* m_left;
    PanelSlider* m_right;
    type_text_scroller* m_text;
    const Article* m_shownText;
    std::map<const Article*, int> m_scrolls;
    PanelField* m_field;

    struct KeyLine { const Hotkey* key; int context; };
    std::vector<KeyLine> m_lines;

    static bool table(int page) { return page >= HelpCreatures && page <= HelpSpells && *helpTableName(page); }
    static std::string pageName(int page)
    {
        return page == ModsPage ? helpText("ui.mods") : page == KeysPage ? helpText("ui.hotkeys")
                                                                          : helpText((std::string("ui.") + helpTableName(page)).c_str());
    }
    std::string place(const char* rest) const { return std::string("help.") + helpTableName(m_page) + "." + rest; }
    PageState& state() { return m_states[m_page]; }
    const ModHelp& mod() const { return m_library.mods[m_mod]; }
    int& article() { return m_articles[mod().folder]; }

    void selectLastMod();
    void header();
    void buttons(const std::vector<std::string>& names, int current, int top);
    std::vector<std::string> categories(const std::vector<HelpObject>& all);
    void articlePage();
    void keyRows(int mod, int context);
    void tablePage();
    void selector(int x, int w, const std::string& text, int action, int value);
    void searchPage();
    void showText(const Article& shown);

    void readIndex();
    void find();
    void open(int page);
    void closeSearch();
    void go(const Found& found);
    void previewFound(const Found& found);
    void use(const std::string& action);
    int selectRow(RowList list);
    void choose(int action, int facet);
    int keptState(int page, const char* name, int otherwise);
    void keepState(int page, const char* name, int value);

protected:
    virtual void build();
    virtual void act(int action, int value);
    virtual void explain(int action, int value);
    virtual void scrolled(PanelSlider& slider);
    virtual void hinted(const std::string& hint)
    {
        // DialogProc (0x1001235c) updates the line on mouse movement.
        // Ctrl+F keeps the previous hint until the pointer moves.
        if (mouseX() >= 0 || m_page != SearchPage)
            m_hint = hint;
        m_parts.back().text = m_hint;
    }
    virtual bool typed(int code, int modifiers);
    virtual void clicked(int px, int py);
    virtual void told(const message& msg);

public:
    HelpWindow(int town);
    void keep();
    bool empty() const { return m_library.mods.empty(); }
};

int HelpWindow::keptState(int page, const char* name, int otherwise)
{
    char key[60];
    sprintf(key, "Help.Page.%d.%s", page, name);
    return keptNumber(key, otherwise);
}

void HelpWindow::keepState(int page, const char* name, int value)
{
    char key[60];
    sprintf(key, "Help.Page.%d.%s", page, name);
    keepNumber(key, value);
}

HelpWindow::HelpWindow(int town)
    : PanelWindow(-1, -1, Width, Height, false), m_page(ModsPage), m_back(ModsPage), m_mod(-1),
      m_context(AllContexts), m_scope(SearchPage), m_result(0),
      m_firstResult(0), m_target(-1), m_keepsPage(town < 0), m_shownText(NULL)
{
    static const int tables[] = { HelpCreatures, HelpArtifacts, HelpHeroes, HelpSpells, HelpSkills, HelpTowns };
    int i;
    for (i = 0; i < sizeof(tables) / sizeof(tables[0]); ++i) {
        // CatalogueSection::SetFilter (0x100287e0) only restores choices
        // that are still present. Creatures' spells have their own category.
        const int page = tables[i];
        PageState& kept = m_states[page];
        kept.category = max(0, keptState(page, "Category", PageState::Any));
        kept.levels = keptState(page, "Levels", PageState::Any);
        const int lastSort = page == HelpSkills || page == HelpTowns ? SortId : SortOther;
        kept.sort = max(0, min(lastSort, keptState(page, "Sort", SortId)));
        kept.row = max(0, keptState(page, "Row", 0));
        for (int facet = 0; facet < HelpObject::Facets; ++facet) {
            const int choice = keptState(page, facet ? "Facet1" : "Facet0", PageState::Any);
            if (page == HelpSpells && !facet && choice == SpellsOfCreatures)
                continue;
            const std::string options = std::string("help.") + helpTableName(page) + ".facets." + numberText(facet) + ".options.";
            while (kept.facets[facet] < choice && hasModText(options + numberText(kept.facets[facet] + 1)))
                ++kept.facets[facet];
        }
    }
    for (i = 0; i < m_library.mods.size(); ++i) {
        const ModHelp& read = m_library.mods[i];
        m_articles[read.folder] = max(0, min(int(read.articles.size()) - 1, keptNumber(("Help." + read.folder + ".Category").c_str(), 0)));
    }
    m_context = max(0, min(Contexts + 1, keptNumber("Help.HotkeyContext", AllContexts)));
    m_keyTop = max(0, keptNumber("Help.HotkeyRow", 0));
    m_page = keptNumber("Help.LastPage", ModsPage);
    if (m_page != KeysPage && !table(m_page))
        m_page = ModsPage;

    append(m_left = new PanelSlider(*this, LeftList, true));
    append(m_right = new PanelSlider(*this, RightList, true));
    append(m_text = articleText("", ContentX + 10, ContentY + 8, ContentW - 16, ContentH - 16));
    append(m_field = new PanelField(20, 38, 194, 20, 0x80, font::PRIMARY, FieldId));
    readIndex();
    if (town >= 0) {
        // OnCreate (0x1000fe82) focuses the town without a search frame.
        m_page = HelpTowns;
        m_states[HelpTowns] = PageState();
        m_target = town;
    }
    if (!table(m_page))
        selectLastMod();
    m_back = m_page;
    ready();
}

// An object catalogue can be the first page without a selected mod.
// EnsureModsLoaded (0x1000E120) selects the saved mod or the first one
// when opening a document, Hotkeys, Search or the mod list.
void HelpWindow::selectLastMod()
{
    if (m_mod >= 0 || m_library.mods.empty())
        return;
    const std::string last = keptText("Help.LastMod");
    m_mod = 0;
    for (int i = 0; i < m_library.mods.size(); ++i)
        if (m_library.mods[i].folder == last) {
            m_mod = i;
            break;
        }
}

void HelpWindow::keep()
{
    for (std::map<int, PageState>::const_iterator at = m_states.begin(); at != m_states.end(); ++at) {
        keepState(at->first, "Category", at->second.category);
        keepState(at->first, "Levels", at->second.levels);
        keepState(at->first, "Sort", at->second.sort);
        keepState(at->first, "Row", at->second.row);
        keepState(at->first, "Facet0", at->second.facets[0]);
        keepState(at->first, "Facet1", at->second.facets[1]);
    }
    for (std::map<std::string, int>::const_iterator read = m_articles.begin(); read != m_articles.end(); ++read)
        keepNumber(("Help." + read->first + ".Category").c_str(), read->second);
    keepNumber("Help.HotkeyContext", m_context);
    keepNumber("Help.HotkeyRow", m_keyTop);
    if (m_mod >= 0)
        keepText("Help.LastMod", mod().folder);
    if (m_keepsPage)
        keepNumber("Help.LastPage", m_page == SearchPage ? m_back : m_page);
}

// ---- its pages ----

void HelpWindow::header()
{
    static const int pages[] = { HelpCreatures, HelpArtifacts, HelpHeroes, HelpSpells, HelpSkills, KeysPage };
    outline(8, 6, 238, 60);
    outline(ContentX, 6, ContentW, 60);
    outline(8, ContentY, 238, ContentH);
    outline(ContentX, ContentY, ContentW, ContentH);
    // HeaderPage::SetActiveButton dims the selected tab. The mod selector
    // remains a regular button so a different document can still be chosen.
    pressable(14, 8, 206, 24, "iHlpMod.def", m_mod < 0 ? helpText("ui.mods") : mod().name, Small, font::PRIMARY)
        .does(ChooseMod).says(helpText("ui.mod_select_hint"));
    strip(14, 36, 206, 24, "", 50).says(helpText("ui.search_hint"));
    outline(14, 36, 206, 24);
    if (m_query.empty() && !m_field->focus)
        label(20, 38, 194, 20, helpText("ui.search_placeholder"), Small, font::PRIMARY, LeftMiddle);
    if (sprite("tpthchk.def")) {
        Part& clear = icon(222, 40, "tpthchk.def", CrossFrame).does(ClearSearch).says(helpText("ui.clear"));
        clear.atOnce = true;
    }
    for (int i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i)
        pressable(254 + i % 3 * 180, 10 + i / 3 * 28, 175, 24, "iHlpPage.def", pageName(pages[i]), Small, font::PRIMARY)
            .does(OpenPage, pages[i]).useless = m_page == pages[i];
    outline(13, 560, 34, 34);
    icon(14, 561, "SECSK32.def", EmptyFrame).does(Guide).says(helpText("ui.guide_hint")).text = richText("{~>CRCOMBAT.def:0:5}");
    outline(249, 560, 471, 34);
    outline(724, 560, 68, 34);
    pressable(725, 561, 66, 32, "iOkay32.def", "", Small, font::PRIMARY)
        .does(Close).key(KEYCODE_ENTER).key(KEYCODE_ESCAPE).key(KEYCODE_F1);
}

void HelpWindow::buttons(const std::vector<std::string>& names, int current, int top)
{
    const int shown = min(int(CategoryRows), names.size());
    m_left->place(m_page == ModsPage ? 226 : 224, 74, 478, names.size(), CategoryRows);
    if (m_page == SearchPage)
        m_left->set_visible(false);
    if (table(m_page)) {
        // The last two creature categories are below the first eleven.
        // Bring the saved choice into view once, then keep the position
        // of this catalogue when switching between tabs.
        int& first = state().categoryTop;
        m_left->put(first < 0 ? current - CategoryRows + 1 : first);
        first = m_left->currentState;
    }
    for (int i = 0; i < shown; ++i) {
        const int row = m_left->currentState + i;
        Part& button = pressable(14, top + i * CategoryPitch, 206, 36, "iHlpCat.def", names[row], Small, font::PRIMARY);
        button.does(Category, row).useless = row == current;
    }
}

// ModContentPage::SetCategory and RebuildText keep a place for each
// article until the help window closes.
void HelpWindow::showText(const Article& shown)
{
    if (shown.text.empty()) {
        m_text->hide();
        return;
    }
    if (!(m_text->status & widget::WIDGET_DRAWN))
        m_text->show();
    if (m_shownText == &shown)
        return;
    slider* scroll = m_text->m_textSlider;
    if (m_shownText)
        m_scrolls[m_shownText] = scroll->currentState;
    m_shownText = &shown;
    m_text->setArticle(shown.text.c_str());
    scroll->SetState(m_scrolls[m_shownText]);
    // scroll_to would paint before the window has saved its background.
    if (scroll->currentState)
        for (int i = 0; i < m_text->m_lineWidgets.size(); ++i)
            m_text->m_lineWidgets[i]->SetText(m_text->m_textLines[scroll->currentState + i].c_str());
}

void HelpWindow::articlePage()
{
    std::vector<std::string> names;
    int i;
    for (i = 0; i < mod().articles.size(); ++i)
        names.push_back(mod().articles[i].name);
    buttons(names, article(), 76);
    const Article& shown = mod().articles[article()];
    if (shown.keys) {
        keyRows(m_mod, AllContexts);
        return;
    }
    showText(shown);
    for (i = 0; i < shown.things.size(); ++i) {
        const Thing& thing = shown.things[i];
        // RebuildObjects (0x1003b950) leaves eight pixels at each
        // edge. A zero width or height selects the default size.
        const int dx = min(thing.x, ContentW - 32), dy = min(thing.y, ContentH - 36);
        const int left = ContentX + dx, top = ContentY + dy;
        const int w = max(20, min(thing.w ? thing.w : 180, ContentW - dx - 8));
        const int h = max(20, min(thing.h ? thing.h : 28, ContentH - dy - 8));
        if (thing.kind == Thing::Text) {
            label(left, top, w, h, richText(thing.value), Small, font::PRIMARY);
        } else if (thing.kind == Thing::Button) {
            Part& made = pressable(left, top, min(175, Width - left), 24, "iHlpPage.def", richText(thing.value),
                                   Small, font::PRIMARY);
            if (!thing.action.empty())
                made.does(UseThing, i);
        } else if (thing.value.size() > 4 && !compareIgnoringCase(thing.value.c_str() + thing.value.size() - 4, ".def")) {
            const CSprite* picture = sprite(thing.value.c_str());
            if (picture && picture->HasFrame(0, thing.frame) && picture->GetWidth() <= w && picture->GetHeight() <= h)
                icon(left, top, thing.value.c_str(), thing.frame);
        } else {
            int width, height;
            if (!helpBitmapSize(thing.value.c_str(), width, height) || width > w || height > h)
                continue;
            plate(left, top, w, h, thing.value.c_str());
        }
    }
}

//   Adventure map
//     [F2]        Choose hero/player
//     [Alt+F2]    Edit current player
//   -------------------------------------- above each context but the first
//   Battle
void HelpWindow::keyRows(int mod, int context)
{
    static const int order[] = { Everywhere, AdventureContext, HeroContext, TownContext,
                                 BattleContext, MenuContext, OtherContext };
    m_lines.clear();
    int i, c;
    int target = -1;
    for (c = 0; c < sizeof(order) / sizeof(order[0]); ++c) {
        if (context && order[context - 1] != order[c])
            continue;
        bool first = true;
        for (i = 0; i < m_library.keys.size(); ++i) {
            const Hotkey& key = m_library.keys[i];
            if (key.context != order[c] || (mod >= 0 && key.mod != mod))
                continue;
            KeyLine line;
            line.context = order[c];
            line.key = NULL;
            if (first)
                m_lines.push_back(line);
            first = false;
            line.key = &key;
            if (i == m_target)
                target = m_lines.size();
            m_lines.push_back(line);
        }
    }
    if (m_lines.empty())
        label(260, 80, 502, KeyPitch, helpText("ui.no_hotkeys"), Medium, font::PRIMARY, LeftMiddle);
    m_right->place(770, 78, 470, m_lines.size(), KeyRows);
    if (mod >= 0)
        m_right->put(m_scrolls[&m_library.mods[mod].articles[article()]]);
    else
        m_right->put(m_keyTop);
    if (target >= 0) {
        // The heading stays in sight above the first key of a context.
        m_right->put(max(0, target - 1));
        m_target = -1;
    }
    if (mod < 0)
        m_keyTop = m_right->currentState;
    for (i = 0; i < KeyRows && m_right->currentState + i < m_lines.size(); ++i) {
        const int row = m_right->currentState + i, y = 80 + i * KeyPitch;
        const KeyLine& line = m_lines[row];
        if (!line.key) {
            if (row)
                outline(260, y, 502, 1, LineColor);
            label(264, y + 2, 498, KeyPitch - 2, contextName(line.context), Medium, font::PRIMARY_DIM, LeftMiddle);
        } else {
            label(268, y, 200, KeyPitch, "[" + line.key->keys + "]", Medium, font::PRIMARY, LeftMiddle);
            // HotkeysSection lists all mods together. The same key on
            // the mod's own page already has its source in the header.
            std::string name = line.key->name;
            if (mod < 0)
                name += " (" + m_library.mods[line.key->mod].name + ")";
            label(470, y, 292, KeyPitch, name, Small, font::PRIMARY, LeftMiddle);
        }
    }
}

std::vector<std::string> HelpWindow::categories(const std::vector<HelpObject>& all)
{
    // "SECSK32.def" has three frames for each skill behind the empty ones.
    enum { Towns = 9, ExpertMagic = kNumMasteries * eSecSkillSchoolOfFireMagic + kNumMasteries - 1 };
    const PageState& now = state();
    const bool ofTowns = m_page == HelpCreatures || m_page == HelpHeroes;
    std::vector<std::string> names;
    for (int c = 0;; ++c) {
        const std::string named = place(("categories." + numberText(c) + ".name").c_str());
        std::string name;
        if (hasModText(named))
            name = richText(modText(named));
        else if (ofTowns && c >= 1 && c <= Towns)
            name = gTownTypeNames[c];
        else
            break;
        int count = 0;
        for (int i = 0; i < all.size(); ++i)
            count += now.includes(all[i], c);
        std::string picture;
        if (m_page == HelpSpells)
            picture = font::PictureText("SECSK32.def", 0,
                                        c >= 1 && c <= kNumSpellSchools ? kNumMasteries * c + ExpertMagic : EmptyFrame) + " ";
        else
            picture = font::PictureText("itpa.def", 0, ofTowns && c <= Towns ? c * 2 : EmptyFrame) + " ";
        // The released captions contain an alignment tag and a leading
        // space before the picture. The closing brace ends that span.
        names.push_back(font::AlignmentText(font::LEFT_JUSTIFIED) + " " + picture +
                        fillText(helpText("formats.category_count"), name, numberText(count)) + "}");
    }
    return names;
}

//   [ value                | v ]
void HelpWindow::selector(int x, int w, const std::string& text, int action, int value)
{
    enum { Y = 78, H = 24, Arrow = 22, ArrowFrame = 2 };
    // The separator covers the last column of the leather bevel.
    strip(x, Y, w - Arrow + 1, H, "", 50);
    label(x, Y, w - Arrow, H, text, Small, font::PRIMARY, Middle);
    outline(x, Y, w, H);
    outline(x + w - Arrow, Y, 1, H);
    icon(x + w - Arrow + 3, Y + 4, "OVBUTN2.def", ArrowFrame);
    Part& whole = label(x, Y, w, H, "", Small, font::PRIMARY);
    whole.does(action, value).says(helpText("ui.dropdown_hint"));
    whole.atOnce = true;
}

void HelpWindow::tablePage()
{
    static const char* const others[] = { "sort.faction_level_id", "sort.artifact", "sort.hero", "sort.level" };
    enum { LineX = 258, SortW = 135, LineEnd = 784, LevelY = 108, LevelH = 22, AllLevels = -1 };
    PageState& now = state();
    int i;
    const std::vector<HelpObject>& all = helpObjects(m_page);
    int most = 0;
    for (i = 0; i < all.size(); ++i)
        most = max(most, all[i].level);
    most = min(most, int(Levels) - 1);
    now.levels &= most ? (1 << (most + 1)) - 1 : PageState::Any;
    const std::vector<std::string> names = categories(all);
    now.category = max(0, min(now.category, int(names.size()) - 1));
    buttons(names, now.category, 78);
    m_objects.clear();
    for (i = 0; i < all.size(); ++i)
        if (now.includes(all[i], now.category))
            m_objects.push_back(all[i]);
    std::stable_sort(m_objects.begin(), m_objects.end(), ObjectOrder(m_page, now.sort));

    // The order, and what may be left out.
    const std::string sort = helpText("ui.sort");
    const int sortLabel = max(16, min(42, textWidth(Small, sort) + 2));
    label(LineX, 78, sortLabel, 24, sort, Small, font::PRIMARY, RightMiddle);
    const char* const other = m_page == HelpCreatures ? others[0] : m_page == HelpArtifacts ? others[1]
                              : m_page == HelpHeroes ? others[2] : others[3];
    selector(LineX + sortLabel + 4, SortW - sortLabel - 4,
             helpText(now.sort == SortName ? "sort.name" : now.sort == SortId ? "sort.id" : other), ChooseSort, 0);
    int facets = 0;
    while (facets < HelpObject::Facets && hasModText(place(("facets." + numberText(facets) + ".name").c_str())))
        ++facets;
    if (most || facets) {
        icon(LineX + SortW + 6, 82, "tpthchk.def", CrossFrame)
            .does(Reset).says(helpText("ui.reset_filters")).atOnce = true;
    }
    for (i = 0; i < facets; ++i) {
        const int start = LineX + SortW + 38, width = (LineEnd - start) / facets, left = start + i * width;
        const int share = i + 1 == facets ? LineEnd - left : width;
        const std::string called = helpText((std::string(helpTableName(m_page)) + ".facets." + numberText(i) + ".name").c_str());
        const int own = max(16, min(max(16, min(78, share / 2)), textWidth(Small, called) + 2));
        label(left, 78, own, 24, called, Small, font::PRIMARY, RightMiddle);
        selector(left + own + 4, max(28, share - own - 8),
                 helpText((std::string(helpTableName(m_page)) + ".facets." + numberText(i) + ".options." +
                           numberText(now.facets[i])).c_str()),
                 ChooseFacet, i);
    }
    int countX = LineX;
    if (most) {
        for (i = AllLevels; i <= most; ++i) {
            const bool on = i < 0 ? !now.levels : (now.levels >> i & 1) != 0;
            const int left = i < 0 ? LineX : 316 + i * 31, w = i < 0 ? 54 : 28;
            outline(left, LevelY, w, LevelH, on ? FrameColor : TableColor);
            const int number = m_page == HelpSpells ? i : i + 1;
            Part& level = label(left, LevelY, w, LevelH, i < 0 ? helpText("ui.all") : numberText(number),
                                Small, font::PRIMARY, Middle);
            level.does(i < 0 ? AnyLevel : Level, i).says(helpText("ui.level_hint")).atOnce = true;
            level.marked = on;
        }
        countX = 324 + (most + 1) * 31;
    }
    label(countX, LevelY, LineEnd - countX, LevelH,
          fillText(helpText("formats.catalogue_results"), numberText(m_objects.size()), numberText(all.size())), Small, font::PRIMARY,
          LeftMiddle);
    if (all.empty())
        return;

    // The pictures. All cells have the size of the first one's.
    //   |<- cellW ->|
    //   |  +-----+  |
    //   |  | pic x  |   x: not in this scenario
    //   |  +-----+  |
    //   | [ name  ] |
    const CSprite* sample = m_page == HelpHeroes ? NULL : sprite(m_page == HelpSpells ? "spells.def" : all[0].sprite);
    int iconW = sample ? sample->GetWidth() : HERO_PORTRAIT_WIDTH,
        iconH = sample ? sample->GetHeight() : HERO_PORTRAIT_HEIGHT;
    if (m_page == HelpArtifacts) {
        iconW = max(47, iconW);
        iconH = max(47, iconH);
    } else if (m_page == HelpCreatures || m_page == HelpSpells) {
        // The two catalogues share a row height (0x10026ead).
        if (const CSprite* creatures = sprite("TwCrPort.def"))
            iconH = max(iconH, creatures->GetHeight());
        if (const CSprite* spells = sprite("spells.def"))
            iconH = max(iconH, spells->GetHeight());
    }
    const bool skills = m_page == HelpSkills;
    int cellW = max(iconW + 12, skills ? 74 : 96), columns = max(1, GridW / cellW);
    const int cellH = max(iconH + 38, skills ? 72 : 88), rows = max(1, GridH / cellH);
    if (skills) {
        const int wanted = (all.size() + 3) / 4;
        if (wanted > columns && GridW / wanted >= max(56, iconW + 8)) {
            columns = wanted;
            cellW = GridW / wanted;
        }
    }
    if (m_objects.empty())
        label(GridX, GridY, GridW, GridH, helpText("ui.no_results"), Medium, font::PRIMARY, Middle);
    const int lines = (m_objects.size() + columns - 1) / columns;
    m_right->place(770, GridY, GridH, lines, rows);
    // CatalogueSection::Redraw hides a scrollbar without a second position.
    if (lines <= rows)
        m_right->set_visible(false);
    if (m_target >= 0) {
        // FocusObject (0x1002a2e0) starts the grid at the selected
        // object's row, even when it would be in view lower down.
        for (i = 0; i < m_objects.size(); ++i)
            if (m_objects[i].id == m_target) {
                now.row = i / columns;
                break;
            }
        m_target = -1;
    }
    m_right->put(now.row);
    now.row = m_right->currentState;
    const std::string hint = helpText("ui.object_hint");
    for (i = 0; i < rows * columns; ++i) {
        const int index = now.row * columns + i;
        if (index >= m_objects.size())
            break;
        const HelpObject& shown = m_objects[index];
        const int x = GridX + i % columns * cellW, y = GridY + i / columns * cellH;
        if (m_page == HelpArtifacts)
            plate(x + (cellW - 47) / 2, y + (iconH - 47) / 2, 47, 47, "artslot.pcx");
        const char* back = m_page == HelpSpells ? spellBack(shown.id) : NULL;
        const CSprite* behind = back ? sprite(back) : NULL;
        if (behind && behind->GetWidth() <= iconW && behind->GetHeight() <= iconH)
            icon(x + (cellW - behind->GetWidth()) / 2, y + (iconH - behind->GetHeight()) / 2, back, 0);
        if (!shown.sprite) {
            plate(x + (cellW - HERO_PORTRAIT_WIDTH) / 2, y, HERO_PORTRAIT_WIDTH, HERO_PORTRAIT_HEIGHT,
                  akHeroTraits[shown.id].m_large_portrait_name);
        } else if (const CSprite* used = sprite(shown.sprite)) {
            icon(x + (cellW - used->GetWidth()) / 2, y + (iconH - used->GetHeight()) / 2, shown.sprite, shown.frame);
        }
        if (objectBanned(m_page, shown.id))
            icon(x + (cellW + iconW) / 2 - 16, y + iconH - 16, "tpthchk.def", CrossFrame);
        strip(x, y + iconH + 2, cellW - 4, 32, shown.name);
        if (shown.id == now.framed)
            outline(x, y, cellW - 4, cellH - 2);
        // CatalogueSection::ProcessMessage takes the press. Only a
        // mouse move updates the hint behind the details (0x10012363).
        Part& target = label(x, y, cellW - 4, cellH - 4, "", Small, font::PRIMARY);
        target.does(OpenObject, shown.id).says(fillText(helpText("formats.object_hint"), helpTitle(shown.name, shown.id), hint));
        target.atOnce = true;
        target.keepHover = true;
    }
}

void HelpWindow::searchPage()
{
    static const int scopes[] = { SearchPage, HelpCreatures, HelpArtifacts, HelpHeroes, HelpSpells, HelpSkills, HelpTowns, ModsPage, KeysPage };
    std::vector<std::string> names;
    int i, current = 0;
    for (i = 0; i < sizeof(scopes) / sizeof(scopes[0]); ++i) {
        names.push_back(scopes[i] ? pageName(scopes[i]) : helpText("ui.all"));
        if (scopes[i] == m_scope)
            current = i;
    }
    buttons(names, current, 78);
    label(258, 78, 526, 28, fillText(helpText("formats.results"), numberText(m_results.size())), Small, font::PRIMARY, LeftMiddle);
    if (m_results.empty())
        label(258, 112, 508, 32, helpText("ui.no_results"), Small, font::PRIMARY, LeftMiddle);
    m_right->place(770, 112, ResultRows * ResultPitch, m_results.size(), ResultRows);
    m_right->put(m_firstResult);
    if (m_results.size() <= ResultRows)
        m_right->set_visible(false);
    for (i = 0; i < ResultRows && m_right->currentState + i < m_results.size(); ++i) {
        const int row = m_right->currentState + i;
        const Found& result = m_results[row];
        Part& made = strip(258, 112 + i * ResultPitch, 508, 32, "  " + result.title, 85);
        made.justify = LeftMiddle;
        made.glows = true;
        made.atOnce = true;
        // SearchPanel::Redraw (0x1002E393) includes the object ID in
        // the hover text. The visible search result stays unnumbered.
        const std::string title = helpTitle(result.title, table(result.page) ? result.id : -1);
        made.does(OpenResult, row).says(fillText(helpText("formats.object_hint"), title, helpText("ui.search_result_hint")));
        if (row == m_result)
            outline(made.x, made.y, made.w, made.h);
    }
}

void HelpWindow::build()
{
    header();
    // It takes what lies behind it from the screen when it is drawn the first time.
    delete m_text->m_background;
    m_text->m_background = NULL;
    const bool text = m_page == ModsPage && !mod().articles[article()].keys;
    if (!text)
        m_text->hide();
    m_right->set_visible(!text);
    if (m_page == ModsPage)
        articlePage();
    else if (m_page == SearchPage)
        searchPage();
    else if (m_page != KeysPage)
        tablePage();
    else {
        std::vector<std::string> names;
        names.push_back(helpText("ui.all"));
        names.push_back(contextName(Everywhere));
        for (int c = AdventureContext; c <= Contexts; ++c)
            names.push_back(contextName(c));
        buttons(names, m_context, 78);
        keyRows(NoRow, m_context);
    }
    // MainDlg creates ERAHDBAR.PCX at 0x1000d3d5. The last part holds
    // the text of the item under the pointer (DialogProc, 0x10011c80).
    strip(250, 561, 469, 32, "", 50);
}

// ---- the search ----

void HelpWindow::readIndex()
{
    // SearchPanel orders the entries by eHelpPage, preserving their
    // original order within a page.
    static const int tables[] = { HelpCreatures, HelpArtifacts, HelpTowns, HelpHeroes, HelpSkills, HelpSpells };
    int i, k;
    Found found;
    for (i = 0; i < m_library.mods.size(); ++i) {
        const ModHelp& read = m_library.mods[i];
        found.page = ModsPage;
        found.mod = i;
        for (k = 0; k < read.articles.size(); ++k) {
            found.id = k;
            found.title = read.name + " / " + read.articles[k].name;
            m_index.push_back(found);
        }
    }
    found.page = KeysPage;
    for (i = 0; i < m_library.keys.size(); ++i) {
        const Hotkey& key = m_library.keys[i];
        found.mod = key.mod;
        found.id = i;
        found.title = m_library.mods[key.mod].name + " / [" + key.keys + "] " + key.name;
        m_index.push_back(found);
    }
    for (i = 0; i < sizeof(tables) / sizeof(tables[0]); ++i) {
        const std::vector<HelpObject>& all = helpObjects(tables[i]);
        found.page = tables[i];
        found.mod = -1;
        for (k = 0; k < all.size(); ++k) {
            found.id = all[k].id;
            found.title = pageName(tables[i]) + " / " + all[k].name;
            m_index.push_back(found);
        }
    }
}

// Each word of the query stands in the title, or the query is the number of an object.
void HelpWindow::find()
{
    m_results.clear();
    m_resultQuery = m_query;
    m_firstResult = m_result = 0;
    const HelpQuery query(m_query);
    for (unsigned i = 0; i < m_index.size(); ++i) {
        const Found& one = m_index[i];
        if (m_scope && one.page != m_scope)
            continue;
        if (query.matches(one.title, table(one.page) ? one.id : -1))
            m_results.push_back(one);
    }
}

void HelpWindow::open(int page)
{
    if (!table(page))
        selectLastMod();
    if (page == SearchPage) {
        if (m_page != SearchPage) {
            m_back = m_page;
            // UpdateMousePosition (0x1002e870) waits for movement in
            // this section. A click on a previous page clears its hint.
            clearPointer();
        }
        m_page = SearchPage;
        // SearchPanel::SetQuery (0x1002df90) keeps the chosen result
        // and scroll position when Ctrl+F returns to the same query.
        if (m_query != m_resultQuery || m_results.empty())
            find();
    } else {
        m_page = page;
        m_right->put(0);
    }
    m_left->put(0);
    m_target = -1;
}

void HelpWindow::closeSearch()
{
    m_query = "";
    m_field->SetText("");
    m_field->displayOffset = 0;
    if (m_page == SearchPage)
        open(m_back);
}

void HelpWindow::go(const Found& target)
{
    // NavigateSearch (0x10010bc0) removes the focus but leaves the
    // query in the header. The cross clears the field.
    const Found found = target;
    SetFocus(NO_WIDGET_ID);
    open(found.page);
    if (found.page == ModsPage) {
        m_mod = found.mod;
        article() = found.id;
    } else if (found.page == KeysPage) {
        const int context = m_library.keys[found.id].context;
        m_context = context == Everywhere ? EverywhereRow : context + 1;
        m_target = found.id;
    } else {
        PageState& now = state();
        now = PageState();
        now.framed = m_target = found.id;
    }
}

// GroupHotkeys (0x1000c200) writes a whole mod's bindings as a document
// for PreviewSearch. An individual binding gets its own, shorter window.
std::string groupedHotkeys(const std::vector<Hotkey>& keys, int mod)
{
    std::string text;
    for (int c = 0; c <= Contexts; ++c) {
        const int context = c ? c : Everywhere;
        bool first = true;
        for (int i = 0; i < keys.size(); ++i) {
            const Hotkey& key = keys[i];
            if (key.mod != mod || key.context != context)
                continue;
            if (first) {
                if (!text.empty())
                    text += "\n";
                text += "{" + contextName(context) + "}\n";
                first = false;
            }
            text += "[" + key.keys + "] " + key.name;
            if (!key.text.empty())
                text += "\n  " + key.text;
            text += "\n";
        }
    }
    return text;
}

void HelpWindow::previewFound(const Found& found)
{
    if (table(found.page)) {
        showHelpObject(found.page, found.id, true);
    } else if (found.page == KeysPage) {
        const Hotkey& key = m_library.keys[found.id];
        KeyPreview window(key, m_library.mods[key.mod].name);
        window.hold();
    } else {
        // MainDlg::PreviewSearch (0x10010d20) uses the plain object card.
        // It appends overlay text, keeps the first picture and omits actions.
        const ModHelp& source = m_library.mods[found.mod];
        const Article& shown = source.articles[found.id];
        std::string text = shown.keys ? groupedHotkeys(m_library.keys, found.mod) : shown.text;
        std::string picture;
        int frame = 0;
        for (int i = 0; i < shown.things.size(); ++i) {
            const Thing& thing = shown.things[i];
            if (thing.kind == Thing::Text)
                text += "\n\n" + richText(thing.value);
            else if (thing.kind == Thing::Picture && picture.empty()) {
                picture = thing.value;
                frame = thing.frame;
            }
        }
        previewHelpArticle(found.title, source.name, text, picture, frame);
    }
}

// ---- what the player does ----

// "creatures:0", "mod:wog:2", "https://...": the actions that an article can have.
void HelpWindow::use(const std::string& action)
{
    static const int tables[] = { HelpCreatures, HelpArtifacts, HelpHeroes, HelpSpells, HelpSkills, HelpTowns };
    if (action == "search") {
        SetFocus(FieldId);
        open(SearchPage);
        return;
    }
    if (action == "guide") {
        act(Guide, 0);
        return;
    }
    if (!compareIgnoringCase(action.c_str(), "http://", 7) || !compareIgnoringCase(action.c_str(), "https://", 8)) {
        followLink(action, "The help of " + mod().name);
        return;
    }
    int i;
    const std::string::size_type gap = action.find(':');
    if (gap != std::string::npos) {
        // ExecuteAction (0x10011420) lowercases the prefix only after
        // testing the two literal commands above.
        const std::string kind = lower(action.substr(0, gap)), rest = action.substr(gap + 1);
        for (i = 0; i < sizeof(tables) / sizeof(tables[0]); ++i)
            if (kind == helpTableName(tables[i])) {
                const int id = parseHelpId(rest);
                if (id >= 0)
                    showHelpObject(tables[i], id, false);
                return;
            }
        if (kind == "mod") {
            const std::string::size_type end = rest.rfind(':');
            const int index = end == std::string::npos ? 0 : parseHelpId(rest.substr(end + 1));
            if (index < 0)
                return;
            const std::string folder = lower(rest.substr(0, end));
            for (i = 0; i < m_library.mods.size(); ++i)
                if (m_library.mods[i].folder == folder) {
                    open(ModsPage);
                    m_mod = i;
                    article() = min(int(mod().articles.size()) - 1, index);
                    return;
                }
        }
    }
    report(("The help of " + mod().name + " has a button that the game does not know: " + action).c_str());
}

// The place of the list is one of the window.
int HelpWindow::selectRow(RowList list)
{
    // Drop the previous page's hint before the popup saves its
    // background. Keep the hovered control until the cursor moves.
    hinted("");
    DrawWindow(true);
    list.x += x;
    list.y += y;
    list.above += y;
    return chooseRow(list);
}

void HelpWindow::choose(int action, int facet)
{
    RowList list;
    int i;
    if (action == ChooseMod) {
        selectLastMod();
        for (i = 0; i < m_library.mods.size(); ++i)
            list.rows.push_back(m_library.mods[i].name);
        list.kind = RowList::Mods;
        list.current = m_mod;
        list.disabled = m_page == ModsPage ? m_mod : NoRow;
        list.x = 14;
        list.y = 34;
        list.w = 230;
        list.above = 6;
        const int row = selectRow(list);
        if (row >= 0) {
            open(ModsPage);
            m_mod = row;
        }
        return;
    }
    // The part that was pressed has the place and the width.
    const Part* pressed = partUnderMouse();
    if (!pressed)
        return;
    // ChooseOption (0x1002a120) adds the arrow's width to the text
    // widget. Our pressed part already spans both.
    PageState& now = state();
    list.kind = RowList::Choices;
    list.disabled = NoRow;
    list.x = pressed->x;
    list.y = pressed->y + pressed->h + 2;
    list.above = pressed->y - 2;
    list.w = pressed->w;
    if (action == ChooseSort) {
        const char* const other = m_page == HelpCreatures ? "sort.faction_level_id" : m_page == HelpArtifacts ? "sort.artifact"
                                  : m_page == HelpHeroes ? "sort.hero" : "sort.level";
        list.rows.push_back(helpText("sort.name"));
        list.rows.push_back(helpText("sort.id"));
        if (m_page != HelpSkills && m_page != HelpTowns)
            list.rows.push_back(helpText(other));
        list.current = now.sort;
    } else {
        const std::string options = place(("facets." + numberText(facet) + ".options.").c_str());
        for (i = 0; hasModText(options + numberText(i)); ++i)
            list.rows.push_back(richText(modText(options + numberText(i))));
        list.current = now.facets[facet];
    }
    const int row = selectRow(list);
    if (row < 0 || row == list.current)
        return;
    if (action == ChooseSort)
        now.sort = row;
    else
        now.facets[facet] = row;
    now.row = 0;
}

void HelpWindow::act(int action, int value)
{
    switch (action) {
    case Close:
        leave(0);
        return;
    case Guide: {
        GuideWindow window;
        window.run();
        break;
    }
    case ChooseMod:
    case ChooseSort:
    case ChooseFacet:
        choose(action, value);
        // DialogProc (0x1001235c) changes the status line only on
        // entering a different widget. Closing the list leaves it blank.
        rebuild();
        hinted("");
        DrawWindow(true);
        return;
    case OpenPage:
        open(value);
        break;
    case ClearSearch:
        closeSearch();
        SetFocus(FieldId);
        break;
    case Category:
        if (m_page == ModsPage) {
            article() = value;
            m_right->put(0);
        } else if (m_page == KeysPage) {
            m_context = value;
            m_keyTop = 0;
        } else if (m_page == SearchPage) {
            static const int scopes[] = { SearchPage, HelpCreatures, HelpArtifacts, HelpHeroes, HelpSpells, HelpSkills, HelpTowns,
                                          ModsPage, KeysPage };
            m_scope = scopes[value];
            find();
        } else {
            state().category = value;
            state().row = 0;
            state().framed = -1;
        }
        break;
    case AnyLevel:
        state().levels = PageState::Any;
        state().row = 0;
        break;
    case Level:
        state().levels ^= 1 << value;
        state().row = 0;
        break;
    case Reset:
        // CatalogueSection::ProcessMessage, 0x1002a8f6. The category
        // stays chosen even when only the order changed.
        state().sort = SortId;
        state().levels = state().facets[0] = state().facets[1] = PageState::Any;
        state().row = 0;
        break;
    case OpenObject:
        showHelpObject(m_page, value, false);
        break;
    case OpenResult:
        m_result = value;
        go(m_results[m_result]);
        break;
    case UseThing:
        use(std::string(mod().articles[article()].things[value].action));
        break;
    }
    refresh();
}

void HelpWindow::explain(int action, int value)
{
    if (action == OpenObject)
        showHelpObject(m_page, value, true);
    else if (action == OpenResult) {
        // Even a right click outside the field releases its focus
        // before the preview saves the screen (0x10011ea0).
        clearPointer();
        if (m_field->focus) {
            SetFocus(NO_WIDGET_ID);
            refresh();
        }
        previewFound(m_results[value]);
    }
}

void HelpWindow::scrolled(PanelSlider& slider)
{
    if (slider.name == LeftList && table(m_page))
        state().categoryTop = slider.currentState;
    if (slider.name == RightList && m_page == SearchPage) {
        m_firstResult = slider.currentState;
        if (!m_results.empty())
            m_result = max(m_firstResult, min(m_result, m_firstResult + ResultRows - 1));
    }
    if (slider.name == RightList && m_page == ModsPage)
        m_scrolls[&mod().articles[article()]] = slider.currentState;
    if (slider.name == RightList && m_page == KeysPage)
        m_keyTop = slider.currentState;
    if (slider.name == RightList && table(m_page))
        state().row = slider.currentState;
    refresh();
}

bool HelpWindow::typed(int code, int modifiers)
{
    // The keys move the list below the mouse.
    const bool left = mouseX() < ContentX;
    m_left->keys(left);
    m_right->keys(!left && m_page != SearchPage);
    if (code == KEYCODE_F && modifiers == MESSAGE_MODIFIER_CONTROL) {
        SetFocus(FieldId);
        open(SearchPage);
        refresh();
        return true;
    }
    if (m_page != SearchPage)
        return false;
    // Resolve the search before the main window tries its own OK shortcut.
    switch (code) {
    case KEYCODE_ENTER:
        if (unsigned(m_result) < m_results.size())
            act(OpenResult, m_result);
        return true;
    case KEYCODE_ESCAPE:
        SetFocus(NO_WIDGET_ID);
        closeSearch();
        break;
    case KEYCODE_UP:
    case KEYCODE_DOWN:
        m_result = max(0, min(int(m_results.size()) - 1, m_result + (code == KEYCODE_UP ? -1 : 1)));
        if (m_result < m_firstResult)
            m_firstResult = m_result;
        else if (m_result >= m_firstResult + ResultRows)
            m_firstResult = m_result - ResultRows + 1;
        break;
    default:
        return false;
    }
    refresh();
    return true;
}

void HelpWindow::clicked(int px, int py)
{
    const bool field = px >= 8 && py >= 34 && px < 220 && py < 62;
    if (field == m_field->focus)
        return;
    SetFocus(field ? int(FieldId) : int(NO_WIDGET_ID));
    refresh();
}

void HelpWindow::told(const message& msg)
{
    if (msg.codeY != FieldId || msg.codeX != widget::WIDGET_SELECT || m_query == m_field->GetText())
        return;
    m_query = m_field->GetText();
    if (m_query.empty())
        closeSearch();
    else
        open(SearchPage);
    refresh();
}
}

// Town and garrison previews share a window class. The subject belongs
// to this instance and expires with it, even when the address is reused.
void helpAboutTown(const heroWindow* view, int townType)
{
    g_quickTown = view;
    g_town = view ? townType : eTownNeutral;
}

int townForHelp(const heroWindow* top)
{
    return top && top == g_quickTown ? g_town : eTownNeutral;
}

void helpWindow()
{
    if (g_open)
        return;
    // The F1 shortcut may interrupt another dialog. ERA_HelpDialog.era
    // saves its result at 0x10013889 and restores it at 0x10013b3a.
    const int reply = gpWindowManager->dialogReturn;
    g_open = true;
    VideoPause();
    const bool classes = previewClassHelp();
    if (classes)
        ResourceManager::ShowClassPictures(true);
    HelpWindow* window = new HelpWindow(townForHelp(gpWindowManager->GetTopWindow()));
    if (!window->empty()) {
        window->run();
        window->keep();
    } else {
        report("The help window finds no text of a mod.");
    }
    delete window;
    if (classes)
        ResourceManager::ShowClassPictures(false);
    VideoResume();
    gpWindowManager->dialogReturn = reply;
    g_open = false;
}
}
