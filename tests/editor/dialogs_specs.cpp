#include "../dialogs/Hand.h"
#include "dialogs_specs.h"

#include <cstdio>
#include <map>
#include <set>
#include <utility>

#include "Dialogs/Layout.h"
#include "Dialogs/WindowPainter.h"
#include "text_compare.h"
#include "Editor/MapDoc.h"
#include "Editor/MapFile.h"
#include "Editor/MapSpecsSheet.h"
#include "Editor/Resources.h"
#include "Editor/TimedEvent.h"

using namespace dialogs;
using map_test::check;
using map_test::checkSame;
using map_test::fail;
using map_test::unpackedBytes;

namespace specs_test {

bool edit(TGameMap& map, Script& script, const Step& step)
{
    TGameMap copy(map);
    TMapSpecsSheet sheet(&copy, TMapDoc::getSpecialTileFrequency());
    script.then(step);
    sheet.run();
    if (!script.isDone())
        throw std::logic_error("the sheet closed too soon");
    const bool changed = sheet.wasModified();
    if (changed)
        map = copy;
    return changed;
}

namespace {

i32 tabsOf(const Dialog& sheet)
{
    for (const Control* control : sheet.children())
        if (control->kind() == Kind::TabStrip)
            return control->id();
    throw std::logic_error("no tabs");
}

}

std::vector<i32> pagesOf(const Dialog& sheet)
{
    std::vector<i32> ids;
    for (const Page* page : dynamic_cast<const Sheet&>(sheet).pages())
        ids.push_back(page->id());
    return ids;
}

Page& turnTo(Dialog& sheet, i32 pageId)
{
    const std::vector<i32> ids = pagesOf(sheet);
    const auto place = std::find(ids.begin(), ids.end(), pageId);
    choose(sheet, tabsOf(sheet), static_cast<i32>(place - ids.begin()));
    return *dynamic_cast<Sheet&>(sheet).activePage();
}

Dialog& panel(Dialog& parent)
{
    Dialog* shown = nullptr;
    for (Control* control : parent.children()) {
        if (control->kind() != Kind::Panel || !control->isVisible())
            continue;
        check(!shown, "one panel shows at a time");
        shown = static_cast<Dialog*>(control);
    }
    if (!shown)
        throw std::logic_error("no panel shows");
    return *shown;
}

namespace {

// The script, with the letters as wide as in the window for the captions.
class Player : public Script {
public:
    explicit Player(WindowPainter* window = nullptr) : m_window(window) {}

    i32 textWidth(const utf8::Text& text) override
    {
        return m_window ? m_window->textWidth(text) : Script::textWidth(text);
    }

private:
    WindowPainter* m_window;
};

// The scenarios and the maps in the campaigns of the two archives.
void forEachMap(const std::function<void(const std::string& name, TGameMap& map)>& visit)
{
    for (const std::string& name : map_test::installedMaps())
        visit(name, *map_test::load(name));
    const std::vector<map_test::CampaignMap> campaignMaps = map_test::campaignMaps();
    for (const map_test::CampaignMap& packed : campaignMaps)
        visit(packed.name, *map_test::load(packed));
    std::printf("%zu maps and %zu of campaigns\n", map_test::installedMaps().size(), campaignMaps.size());
}

// --- A walk through the sheet -------------------------------------------------------

// Goes through the pages and through all that they lead to: each player, each
// kind of condition, each rumor, each timed event and the definition of the
// first hero. Everything is left as it was, and the sheet stays open.
class Walk {
public:
    // Runs for each page and panel while it is in front.
    using Look = std::function<void(Dialog& front, Dialog& part)>;

    Walk(Script& script, Look look) : m_script(script), m_look(std::move(look)) {}

    void operator()(Dialog& sheet, bool showsHeroes = true)
    {
        for (const i32 id : pagesOf(sheet)) {
            if (id == IDD_MAP_SPECS_AVAILABLE_HEROES && !showsHeroes)
                continue;
            Page& page = turnTo(sheet, id);
            m_look(sheet, page);
            ++m_pages;
            switch (id) {
            case IDD_MAP_SPECS_PLAYER_SPECS:
                goThroughPlayers(sheet, page);
                break;
            case IDD_MAP_SPECS_RUMORS:
                m_rumors += openItems(page, IDC_RUMORS_LIST, IDC_RUMORS_EDIT_BUTTON);
                break;
            case IDD_MAP_SPECS_TIMED_EVENTS:
                m_events += openItems(page, IDC_EVENTS_LIST, IDC_EVENTS_EDIT_BUTTON);
                break;
            case IDD_MAP_SPECS_VICTORY_COND:
            case IDD_MAP_SPECS_LOSS_COND:
                goThroughConditions(sheet, page);
                break;
            case IDD_MAP_SPECS_AVAILABLE_HEROES:
                choose(page, IDC_HERO_LIST, 0);
                if (page.control(IDC_PROPERTIES_BUTTON).isUsable())
                    openSelected(page, IDC_PROPERTIES_BUTTON);
                break;
            default:
                break;
            }
        }
    }

    void print() const
    {
        std::printf("%6d pages of specifications, %d players, %d rumors, %d timed events, %d panels of conditions\n", m_pages,
                    m_players, m_rumors, m_events, m_conditions);
        std::printf("%6d dialogs that OK could not close\n", m_heldOff);
    }

private:
    // From the last player to the first, who was in front.
    void goThroughPlayers(Dialog& sheet, Page& page)
    {
        if (!page.control(IDC_PLAYER_COMBO).isUsable())
            return;
        for (i32 index = page.get<Combo>(IDC_PLAYER_COMBO).count() - 1; index >= 0; --index) {
            choose(page, IDC_PLAYER_COMBO, index);
            m_look(sheet, page);
            ++m_players;
        }
    }

    // Each kind that the map can have, and the first one again.
    void goThroughConditions(Dialog& sheet, Page& page)
    {
        const std::vector<Button*> kinds = page.get<Button>(IDC_NONE_RADIO).group();
        const i32 now = page.radio(IDC_NONE_RADIO);
        for (const Button* kind : kinds) {
            if (!kind->isUsable())
                continue;
            press(page, kind->id());
            m_look(sheet, page);
            ++m_conditions;
        }
        press(page, kinds[static_cast<size_t>(now)]->id());
    }

    i32 openItems(Page& page, i32 listId, i32 buttonId)
    {
        const auto& items = page.get<List>(listId);
        // By number, because an item that is confirmed goes behind others of
        // the same name.
        for (i32 number = 0; number < items.count(); ++number) {
            choose(page, listId, items.itemWith(number));
            openSelected(page, buttonId);
        }
        return items.count();
    }

    // The dialog behind a button, all its pages and OK.
    void openSelected(Page& page, i32 buttonId)
    {
        m_script.then([this](Dialog& front) {
            if (dynamic_cast<Sheet*>(&front)) {
                for (const i32 id : pagesOf(front))
                    m_look(front, turnTo(front, id));
            } else {
                m_look(front, front);
            }
            if (front.control(IDOK).isUsable()) {
                press(front, IDOK);
            } else {
                ++m_heldOff;
                press(front, IDCANCEL);
            }
        });
        press(page, buttonId);
    }

    Script& m_script;
    Look m_look;
    i32 m_pages = 0;
    i32 m_players = 0;
    i32 m_rumors = 0;
    i32 m_events = 0;
    i32 m_conditions = 0;
    i32 m_heldOff = 0;
};

// What OK changes by itself, once the heroes' page was in front: a hero whom
// the edition of the map does not have is no longer disabled
// (TMapSpecsAvailableHeroesPage::onOK). In the maps of the expansions this is
// Lord Haart; those of the first game do not save the others. A build with the
// fixes leaves them alone.
TGameMap withoutMissingHeroes(const TGameMap& map)
{
    if (map_test::kFixesBugs)
        return map;
    std::bitset<kNumHeroes> disabledHeroes = map.getDisabledHeroes();
    for (i32 hero = 0; hero < kNumHeroes; ++hero)
        if (!THero::s_akTraits[hero].m_gameVersions[map.getVersion()])
            disabledHeroes.reset(static_cast<size_t>(hero));
    TGameMap changed(map);
    changed.setDisabledHeroes(disabledHeroes);
    return changed;
}

// Opens each map's specifications, confirms them as they are, and compares
// the saved map with that of the model alone: first without a look at the
// heroes' page, then with it.
void unchanged()
{
    Player script;
    Desktop desktop(script, kMapEditorResources);
    Walk walk(script, [](Dialog&, Dialog&) {});
    i32 enabledHeroes = 0;
    forEachMap([&](const std::string& name, TGameMap& map) {
        const auto confirm = [&](bool showsHeroes) {
            return edit(map, script, [&walk, showsHeroes](Dialog& front) {
                walk(front, showsHeroes);
                press(front, IDOK);
            });
        };
        const std::string saved = unpackedBytes(map);
        check(!confirm(false), name + ": OK changes nothing");
        checkSame(saved, unpackedBytes(map), name);
        const TGameMap expected = withoutMissingHeroes(map);
        const bool lacksHeroes = expected.getDisabledHeroes() != map.getDisabledHeroes();
        check(confirm(true) == lacksHeroes, name + ": OK changes only the heroes that the edition lacks");
        checkSame(unpackedBytes(expected), unpackedBytes(map), name + " with the heroes' page");
        enabledHeroes += unpackedBytes(map) != saved;
    });
    walk.print();
    std::printf("%6d maps in which OK made Lord Haart available\n", enabledHeroes);
}

// --- Every map changed and changed back --------------------------------------------

// Changes one thing on each page that has something to change, and when it
// meets the map again, back. Everything else in the sheet goes into the map with
// it, both times.
class Rewrite {
public:
    Rewrite(Script& script, const TGameMap& map) : m_script(script), m_heroesOnMap(map.getHeroesOnMap()) {}

    // How many bytes of the saved map the last pass changed.
    i32 takeBytes() { return std::exchange(m_bytes, 0); }

    void operator()(Dialog& sheet)
    {
        changeRadio(turnTo(sheet, IDD_MAP_SPECS_GENERAL), IDC_DIFFICULTY_EASY_RADIO);
        changePlayers(turnTo(sheet, IDD_MAP_SPECS_PLAYER_SPECS));
        turnTo(sheet, IDD_MAP_SPECS_TEAMS);
        changeItems(turnTo(sheet, IDD_MAP_SPECS_RUMORS), IDC_RUMORS_LIST, IDC_RUMORS_EDIT_BUTTON,
                    [this](Dialog& front) { changeRumor(front); });
        changeItems(turnTo(sheet, IDD_MAP_SPECS_TIMED_EVENTS), IDC_EVENTS_LIST, IDC_EVENTS_EDIT_BUTTON,
                    [this](Dialog& front) { changeEvent(front); });
        changeCondition(turnTo(sheet, IDD_MAP_SPECS_VICTORY_COND));
        turnTo(sheet, IDD_MAP_SPECS_LOSS_COND);
        changeCheck(turnTo(sheet, IDD_MAP_SPECS_AVAILABLE_HEROES), IDC_HERO_LIST);
        changeCheck(turnTo(sheet, IDD_MAP_SPECS_ARTIFACTS), IDC_ENABLED_ARTIFACTS_LIST);
        changeCheck(turnTo(sheet, IDD_MAP_SPECS_SPELLS), IDC_AVAILABLE_SPELLS_LIST);
        changeCheck(turnTo(sheet, IDD_MAP_SPECS_SEC_SKILLS), IDC_AVAILABLE_SEC_SKILLS_LIST);
        press(sheet, IDOK);
    }

private:
    // The first answer for a key, later ones being ignored.
    i32 first(const std::string& key, i32 value) { return m_first.emplace(key, value).first->second; }
    // The value to change to: the next one, or the first again.
    i32 other(const std::string& key, i32 now, i32 count)
    {
        const i32 old = first(key, now);
        return old == now ? (now + 1) % count : old;
    }

    void changeRadio(Dialog& dialog, i32 firstId)
    {
        const std::vector<Button*> group = dialog.get<Button>(firstId).group();
        const i32 to = other(std::to_string(firstId), dialog.radio(firstId), static_cast<i32>(group.size()));
        press(dialog, group[static_cast<size_t>(to)]->id());
        ++m_bytes;
    }

    // The behaviour of each player.
    void changePlayers(Dialog& page)
    {
        if (!page.control(IDC_PLAYER_COMBO).isUsable())
            return;
        for (i32 player = 0; player < page.get<Combo>(IDC_PLAYER_COMBO).count(); ++player) {
            choose(page, IDC_PLAYER_COMBO, player);
            const auto& behaviors = page.get<Combo>(IDC_BEHAVIOR_COMBO);
            choose(page, IDC_BEHAVIOR_COMBO,
                   other("player " + std::to_string(player), behaviors.selected(), behaviors.count()));
            ++m_bytes;
        }
    }

    void changeItems(Dialog& page, i32 listId, i32 buttonId, const Step& change)
    {
        const auto& items = page.get<List>(listId);
        for (i32 number = 0; number < items.count(); ++number) {
            m_script.then(change);
            choose(page, listId, items.itemWith(number));
            press(page, buttonId);
        }
    }

    // The last bit of the last character, which is a letter or a full stop.
    void changeRumor(Dialog& front)
    {
        std::string text = front.control(IDC_RUMOR_TEXT_EDIT).text().bytes();
        text.back() = static_cast<char>(text.back() ^ 1);
        type(front, IDC_RUMOR_TEXT_EDIT, utf8::Text::fromBytes(text));
        press(front, IDOK);
        ++m_bytes;
    }

    // Whether it is for the first player of the map.
    void changeEvent(Dialog& front)
    {
        turnTo(front, IDD_EDIT_TIMED_EVENT_RESOURCES);
        Page& page = turnTo(front, IDD_EDIT_TIMED_EVENT_GENERAL);
        for (const i32 id : { IDC_EVENT_PLAYER1_CHECK, IDC_EVENT_PLAYER2_CHECK, IDC_EVENT_PLAYER3_CHECK,
                              IDC_EVENT_PLAYER4_CHECK, IDC_EVENT_PLAYER5_CHECK, IDC_EVENT_PLAYER6_CHECK,
                              IDC_EVENT_PLAYER7_CHECK, IDC_EVENT_PLAYER8_CHECK })
            if (page.control(id).isUsable()) {
                press(page, id);
                ++m_bytes;
                break;
            }
        press(front, IDOK);
    }

    // Whether it counts for the computer too, or else beside the normal victory.
    void changeCondition(Dialog& page)
    {
        Dialog& condition = panel(page);
        for (Control* control : condition.children())
            if (control->id() == IDD_VICTORY_CONDITION_GENERAL) {
                auto& general = static_cast<Dialog&>(*control);
                press(general, general.children().back()->id());
                ++m_bytes;
            }
    }

    // The first box that is off, so that no rule about the last one that is on
    // meddles, or else the first of all. A hero on the map stays available.
    void changeCheck(Dialog& page, i32 listId)
    {
        const auto& items = page.get<CheckList>(listId);
        if (!items.isItemEnabled(0))
            return;
        const auto isFree = [&](i32 index) {
            return listId != IDC_HERO_LIST || !m_heroesOnMap[static_cast<size_t>(items.itemData(index))];
        };
        i32 index = 0;
        while (index < items.count() && (items.check(index) || !isFree(index)))
            ++index;
        for (i32 other = 0; index == items.count(); ++other)
            if (isFree(other))
                index = other;
        toggle(page, listId, first(std::to_string(listId), index));
        ++m_bytes;
    }

    Script& m_script;
    const std::bitset<kNumHeroes> m_heroesOnMap;
    std::map<std::string, i32> m_first;
    i32 m_bytes = 0;
};

i32 differentBytes(const std::string& left, const std::string& right)
{
    i32 count = 0;
    for (size_t at = 0; at < left.size(); ++at)
        count += left[at] != right[at];
    return count;
}

void rewritten()
{
    Player script;
    Desktop desktop(script, kMapEditorResources);
    i32 changes = 0;
    forEachMap([&](const std::string& name, TGameMap& map) {
        const std::string saved = unpackedBytes(withoutMissingHeroes(map));
        Rewrite rewrite(script, map);
        check(edit(map, script, std::ref(rewrite)), name + " is changed");
        const std::string changed = unpackedBytes(map);
        const i32 expected = rewrite.takeBytes();
        changes += expected;
        check(changed.size() == saved.size(), name + " keeps its size");
        const i32 different = differentBytes(saved, changed);
        if (different != expected)
            fail("%s: %d bytes changed and not %d", name.c_str(), different, expected);
        check(edit(map, script, std::ref(rewrite)), name + " is changed again");
        checkSame(saved, unpackedBytes(map), name + " changed back");
    });
    std::printf("%6d bytes changed and changed back\n", changes);
}

// --- Every map in another shape ------------------------------------------------------

// A player whose towns and heroes went with the underground, and who stays
// (TMapSpecsPlayerSpecsPage::onOK). When the map is loaded again nobody can play
// that colour. A build with the fixes has none.
bool hasLostPlayer(const TGameMap& map)
{
    for (i32 player = 0; player < kNumPlayers; ++player)
        if (map.getPlayers()[player].getBPresent() != map.isPlayerPresent(TPlayer(player)))
            return true;
    return false;
}

// Makes each map one of Shadow of Death and takes or adds the underground, after
// a look at every page, so that each writes what it had read from the map as it
// was. The map must be the same when it comes back from its file.
void reshaped()
{
    Player script;
    Desktop desktop(script, kMapEditorResources);
    Walk walk(script, [](Dialog&, Dialog&) {});
    i32 deleted = 0;
    i32 lost = 0;
    forEachMap([&](const std::string& name, TGameMap& map) {
        const bool wasTwoLayer = map.isTwoLayer();
        edit(map, script, [&](Dialog& sheet) {
            walk(sheet);
            Page& page = turnTo(sheet, IDD_MAP_SPECS_GENERAL);
            press(page, IDC_VERSION_SOD_RADIO);
            press(page, IDC_TWO_LEVEL_MAP_CHECK);
            if (wasTwoLayer)
                script.then([](Dialog& question) { press(question, IDYES); });
            press(sheet, IDOK);
        });
        check(map.getVersion() == GAME_VERSION_SOD && map.isTwoLayer() != wasTwoLayer, name + " has another shape");
        deleted += wasTwoLayer;
        const std::string saved = unpackedBytes(map);
        const std::auto_ptr<TGameMap> loaded = map_test::load({ name, packMap(map) });
        if (!map_test::kFixesBugs && hasLostPlayer(map))
            ++lost;
        else
            checkSame(saved, unpackedBytes(withoutMissingHeroes(*loaded)), name + " in another shape");
    });
    std::printf("%6d maps lost their underground, %d of them with the last a player had\n", deleted, lost);
}

// --- Captions and pictures ---------------------------------------------------------

// Lists every text of the sheet and its dialogs that does not fit, for all maps.
void captions()
{
    const std::unique_ptr<WindowPainter> window = openHiddenWindow("Dialogs", { 1100, 820 });
    Player script(window.get());
    Desktop desktop(script, kMapEditorResources);
    std::set<std::string> found;
    i32 looks = 0;
    Walk walk(script, [&](Dialog& front, Dialog&) {
        ++looks;
        for (const Misfit& misfit : misfits(front))
            found.insert(std::to_string(misfit.control->parent() ? misfit.control->parent()->id() : 0) + " "
                         + std::to_string(misfit.control->id()) + ": \"" + misfit.text.bytes() + "\" needs "
                         + std::to_string(misfit.needed) + " and has " + std::to_string(misfit.room));
    });
    forEachMap([&](const std::string&, TGameMap& map) {
        edit(map, script, [&walk](Dialog& front) {
            walk(front);
            press(front, IDCANCEL);
        });
    });
    for (const std::string& misfit : found)
        fail("dialog %s", misfit.c_str());
    std::printf("%6d dialogs and pages looked at\n", looks);
}

// How much a page or dialog shows, for the pictures.
i32 contentsOf(const Dialog& part)
{
    i32 amount = 0;
    for (const Control* control : part.children()) {
        if (!control->isVisible())
            continue;
        if (const auto* inside = dynamic_cast<const Dialog*>(control))
            amount += contentsOf(*inside);
        else if (const auto* items = dynamic_cast<const ItemControl*>(control))
            amount += items->count() + (items->selected() != -1);
        else if (const auto* button = dynamic_cast<const Button*>(control))
            amount += (button->check() == 1) + button->isEnabled();
        else if (dynamic_cast<const Edit*>(control))
            amount += static_cast<i32>(control->text().size()) / 10;
    }
    return amount;
}

// Writes a picture of each page, panel and dialog, once with little in it and
// once with much.
void pictures(const std::string& folder)
{
    const std::unique_ptr<WindowPainter> window = openHiddenWindow("Dialogs", { 1100, 820 });
    Player script(window.get());
    Desktop desktop(script, kMapEditorResources);
    std::map<std::string, i32> most;
    std::string where;
    Walk walk(script, [&](Dialog& front, Dialog& part) {
        std::string name = std::string(kMapEditorResources.dialog(part.id()).name.bytes());
        if (part.id() == IDD_MAP_SPECS_VICTORY_COND || part.id() == IDD_MAP_SPECS_LOSS_COND)
            name += "_" + std::to_string(part.radio(IDC_NONE_RADIO));
        const i32 contents = contentsOf(part);
        const auto known = most.find(name);
        if (known != most.end() && known->second >= contents)
            return;
        most[name] = contents;
        // Dear ImGui is done with a new window after a few pictures.
        for (i32 picture = 0; picture < 4; ++picture)
            window->paint(desktop, false);
        const std::string file = name + (known == most.end() ? "_poor" : "_rich");
        check(window->savePicture(utf8::Text::fromBytes(folder + "/" + file + ".png"), &front), file + " is written");
        std::printf("%s: %s\n", file.c_str(), where.c_str());
    });
    forEachMap([&](const std::string& name, TGameMap& map) {
        where = name;
        edit(map, script, [&walk](Dialog& front) {
            walk(front);
            press(front, IDCANCEL);
        });
    });
}

}

}

i32 main(i32 argc, char** argv)
{
    const std::string test = argc > 1 ? argv[1] : "";
    return map_test::runTest([&] {
        map_test::startEditor();
        if (test == "unchanged")
            specs_test::unchanged();
        else if (test == "rewritten")
            specs_test::rewritten();
        else if (test == "reshaped")
            specs_test::reshaped();
        else if (test == "captions")
            specs_test::captions();
        else if (test == "pictures" && argc > 2)
            specs_test::pictures(argv[2]);
        else if (test == "edits")
            specs_test::edits();
        else
            fail("no test %s", test.c_str());
    });
}
