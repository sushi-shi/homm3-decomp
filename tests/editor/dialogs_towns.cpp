#include "dialogs_towns.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <utility>

#include "Dialogs/Layout.h"
#include "Dialogs/WindowPainter.h"
#include "lodfile.h"
#include "text_compare.h"
#include "Editor/AbandonedMinePropsDlg.h"
#include "Editor/FlaggablePropsDlg.h"
#include "Editor/GarrisonPropsDlg.h"
#include "Editor/Generator.h"
#include "Editor/HolyGrailPropsDlg.h"
#include "Editor/MapFile.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/RandomGeneratorPropsDlg.h"
#include "Editor/Resources.h"
#include "Editor/ScholarPropsDlg.h"
#include "Editor/ShrinePropsDlg.h"
#include "Editor/SignPropsDlg.h"
#include "Editor/TownPropsSheet.h"
#include "Editor/WitchHutPropsDlg.h"

using namespace dialogs;
using map_test::check;
using map_test::checkSame;
using map_test::fail;
using map_test::unpackedBytes;

namespace towns_test {

// --- Opening an object's properties ------------------------------------------

bool EditContext::onEditProperties(TGameObject*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(THeroPlaceholder*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TNonRandomHero*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TRandomHero*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TPrison*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TEvent*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TMonster*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TGameArtifact*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TSpellScroll*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TGameResource*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TBlackBox*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TSeersHut*, TGameMap*, bool, u32) { return false; }
bool EditContext::onEditProperties(TQuestGuard*, TGameMap*, bool, u32) { return false; }

template <class DialogClass>
bool EditContext::open(Kind kind, DialogClass&& dialog)
{
    m_kind = kind;
    m_script.then(m_step);
    dialog.run();
    if (!m_script.isDone())
        throw std::logic_error("the dialog closed too soon");
    return dialog.wasModified();
}

bool EditContext::onEditProperties(TTown*, TGameMap* map, bool secondLayer, u32 id)
{
    return open(Kind::Town, TTownPropsSheet(map, secondLayer, id));
}

bool EditContext::onEditProperties(TFlaggableObject* object, TGameMap*, bool, u32)
{
    // An abandoned mine from a map before Armageddon's Blade has no properties.
    if ((object->getType() == MINE || object->getType() == ABANDONED_MINE)
        && object->getExtra() >= kNumGameResourceTypes)
        return false;
    return open(Kind::Flaggable, TFlaggablePropsDlg(object));
}

bool EditContext::onEditProperties(TAbandonedMine* object, TGameMap*, bool, u32)
{
    return open(Kind::AbandonedMine, TAbandonedMinePropsDlg(object));
}

bool EditContext::onEditProperties(TGarrison* object, TGameMap* map, bool, u32)
{
    return open(Kind::Garrison, TGarrisonPropsDlg(object, map->getVersion()));
}

bool EditContext::onEditProperties(TSign* object, TGameMap*, bool, u32)
{
    return open(Kind::Sign, TSignPropsDlg(object));
}

bool EditContext::onEditProperties(TScholar* object, TGameMap*, bool, u32)
{
    return open(Kind::Scholar, TScholarPropsDlg(object));
}

bool EditContext::onEditProperties(THolyGrail* object, TGameMap*, bool, u32)
{
    return open(Kind::Grail, THolyGrailPropsDlg(object));
}

bool EditContext::onEditProperties(TShrine* object, TGameMap*, bool, u32)
{
    return open(Kind::Shrine, TShrinePropsDlg(object));
}

bool EditContext::onEditProperties(TRandomGenerator*, TGameMap* map, bool secondLayer, u32 id)
{
    return open(Kind::RandomDwelling, TRandomGeneratorPropsDlg(map, secondLayer, id));
}

bool EditContext::onEditProperties(TRandomlyAlignedGenerator*, TGameMap* map, bool secondLayer, u32 id)
{
    return open(Kind::RandomDwelling, TRandomlyAlignedGeneratorPropsDlg(map, secondLayer, id));
}

bool EditContext::onEditProperties(TRandomlyLeveledGenerator* object, TGameMap*, bool, u32)
{
    return open(Kind::RandomDwelling, TRandomlyLeveledGeneratorPropsDlg(object));
}

bool EditContext::onEditProperties(TWitchHut* object, TGameMap* map, bool, u32)
{
    return open(Kind::WitchHut, TWitchHutPropsDlg(object, map->getVersion()));
}

std::vector<TMapObjectRef> objectsOf(const TGameMap& map)
{
    std::vector<TMapObjectRef> objects;
    for (const bool secondLayer : { false, true }) {
        if (secondLayer && !map.isTwoLayer())
            continue;
        const TGameMap::TLayer& layer = map.getLayer(secondLayer);
        for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id)
            objects.push_back(TMapObjectRef(secondLayer, *id));
    }
    return objects;
}

std::string nameOf(const TGameMap& map, const TMapObjectRef& ref)
{
    const TTilePoint place = map.getObjectLoc(ref);
    return map.getPObject(ref)->getTypeName() + " at " + std::to_string(place.x()) + "," + std::to_string(place.y())
        + "," + std::to_string(ref.getBSecondLayer());
}

bool edit(TGameMap& map, const TMapObjectRef& ref, Script& script, const Step& step, Kind* kind)
{
    TGameMap copy(map);
    auto* object = dynamic_cast<TGUIGameObject*>(copy.getPLayer(ref.getBSecondLayer())->getPObject(ref.getObjectID()));
    EditContext context(script, step);
    const bool changed = object->edit(&context, &copy, ref.getBSecondLayer(), ref.getObjectID());
    if (changed)
        map = copy;
    if (kind)
        *kind = context.kind();
    return changed;
}

// --- Pages and panels ----------------------------------------------------------

namespace {

TabStrip* tabsOf(Dialog& sheet)
{
    for (Control* control : sheet.children())
        if (control->kind() == dialogs::Kind::TabStrip)
            return static_cast<TabStrip*>(control);
    return nullptr;
}

}

i32 pageCount(Dialog& sheet)
{
    const TabStrip* tabs = tabsOf(sheet);
    return tabs ? tabs->count() : 0;
}

Page& turnTo(Dialog& sheet, i32 index)
{
    choose(sheet, tabsOf(sheet)->id(), index);
    return *dynamic_cast<Sheet&>(sheet).activePage();
}

Dialog& panel(Dialog& parent, i32 id)
{
    return parent.get<Dialog>(id);
}

namespace {

// The script, with the letters as wide as in the window for the captions.
class Player : public Script {
public:
    explicit Player(WindowPainter* window = nullptr) : m_window(window) {}

    i32 textWidth(const std::string& text) override
    {
        return m_window ? m_window->textWidth(text) : Script::textWidth(text);
    }

private:
    WindowPainter* m_window;
};

const std::map<Kind, const char*> kKindNames = {
    { Kind::Town, "towns" },
    { Kind::RandomDwelling, "random dwellings" },
    { Kind::Flaggable, "flaggable objects" },
    { Kind::Garrison, "garrisons" },
    { Kind::AbandonedMine, "abandoned mines" },
    { Kind::Grail, "grails" },
    { Kind::Shrine, "shrines" },
    { Kind::Sign, "signs and bottles" },
    { Kind::WitchHut, "witch huts" },
    { Kind::Scholar, "scholars" },
};

void printCounts(const std::map<Kind, i32>& counts)
{
    for (const auto& count : counts)
        if (count.first != Kind::None)
            std::printf("%6d %s\n", count.second, kKindNames.at(count.first));
}

// --- Every object of every map ----------------------------------------------------

// The scenarios and the maps in the campaigns of the two archives. A
// campaign is a row of gzip streams, its header and then its maps:
//
//     1F 8B 08 ... 0B header | 1F 8B 08 ... 0B map | 1F 8B 08 ... 0B map
void forEachMap(const std::function<void(const std::string& name, TGameMap& map)>& visit)
{
    for (const std::string& name : map_test::installedMaps())
        visit(name, *map_test::load(name));
    static struct : TGameMap::TClient {
        void onMapObjectRemoved(bool, TMapLayerObjectID) override {}
    } client;
    const std::string stream("\x1f\x8b\x08\0\0\0\0\0\0\x0b", 10);
    i32 count = 0;
    for (const char* archiveName : { "Data\\H3bitmap.lod", "Data\\H3ab_bmp.lod" }) {
        LODFile archive;
        check(archive.open(archiveName, 1) == 0, archiveName);
        for (const LODEntry& entry : archive.subindex) {
            const std::string name = entry.name;
            if (name.size() < 4 || compareIgnoringCase(name.c_str() + name.size() - 4, ".h3c") != 0)
                continue;
            std::string data(entry.size, '\0');
            archive.pointAt(entry.name);
            archive.read(&data[0], entry.size);
            i32 number = 0;
            for (size_t at = data.find(stream, 1); at != std::string::npos; at = data.find(stream, at + 1)) {
                visit(name + ", map " + std::to_string(++number), *unpackMap(&client, data.substr(at)));
                ++count;
            }
        }
    }
    std::printf("%zu maps and %d of campaigns\n", map_test::installedMaps().size(), count);
}

// Walks through a dialog: every page of a sheet and every timed event of a
// town, and presses OK.
class Walk {
public:
    // Runs for the dialog, or for each page while it is in front.
    using Look = std::function<void(Dialog& front, Dialog& part)>;

    Walk(Script& script, Look look) : m_script(script), m_look(std::move(look)) {}

    void operator()(Dialog& front)
    {
        const i32 pages = pageCount(front);
        if (pages == 0)
            m_look(front, front);
        for (i32 index = 0; index < pages; ++index) {
            Page& page = turnTo(front, index);
            if (page.id() == IDD_TOWN_PROPS_TIMED_EVENTS)
                openEvents(page);
            m_look(front, page);
        }
        // An event without a name cannot be confirmed.
        if (front.control(IDOK).isUsable()) {
            press(front, IDOK);
        } else {
            ++m_heldOff;
            press(front, IDCANCEL);
        }
    }

    i32 events() const { return m_events; }
    i32 heldOff() const { return m_heldOff; }

private:
    void openEvents(Page& page)
    {
        const i32 count = page.get<List>(IDC_TOWN_EVENTS_LIST).count();
        for (i32 index = 0; index < count; ++index) {
            choose(page, IDC_TOWN_EVENTS_LIST, index);
            m_script.then([this](Dialog& front) { (*this)(front); });
            press(page, IDC_EVENTS_EDIT_BUTTON);
            check(page.get<List>(IDC_TOWN_EVENTS_LIST).selected() == index, "an event stays in its place");
            ++m_events;
        }
    }

    Script& m_script;
    Look m_look;
    i32 m_events = 0;
    i32 m_heldOff = 0;
};

// Opens each object's properties, confirms them as they are, and compares
// the saved map with that of the model alone.
void unchanged()
{
    Player script;
    Desktop desktop(script, kMapEditorResources);
    std::map<Kind, i32> counts;
    Walk walk(script, [](Dialog&, Dialog&) {});
    forEachMap([&](const std::string& name, TGameMap& map) {
        const std::string saved = unpackedBytes(map);
        for (const TMapObjectRef& ref : objectsOf(map)) {
            Kind kind = Kind::None;
            const std::string object = nameOf(map, ref);
            if (edit(map, ref, script, std::ref(walk), &kind))
                fail("%s: OK changed the %s", name.c_str(), object.c_str());
            ++counts[kind];
        }
        checkSame(saved, unpackedBytes(map), name);
    });
    printCounts(counts);
    std::printf("%6d timed events of towns, %d without a name\n", walk.events(), walk.heldOff());
}


// --- Every object changed and changed back ---------------------------------------

// Changes one thing in the dialog of each object, and when it meets the
// object again, back. Everything else that the dialog holds goes into the
// map with it, both times.
class Rewrite {
public:
    explicit Rewrite(Script& script) : m_script(script) {}

    // How many bytes of the saved map the last pass changed at least, and how
    // many more it may have.
    i32 takeBytes() { return std::exchange(m_bytes, 0); }
    i32 takeMore() { return std::exchange(m_more, 0); }

    void operator()(Dialog& front, const std::string& object)
    {
        switch (front.id()) {
        case IDD_FLAGGABLE_PROPS:
        case IDD_GARRISON_PROPS:
            changeRadio(front, IDC_NONE_RADIO, object);
            break;
        case IDD_HOLY_GRAIL_PROPS:
            changeNumber(front, IDC_RADIUS_EDIT);
            break;
        case IDD_SIGN_PROPS:
            changeMessage(front, object);
            break;
        case IDD_WITCH_HUT_PROPS:
            changeSkill(front.get<CheckList>(IDC_POTENTIAL_SKILLS_LIST), object);
            break;
        case IDD_SHRINE_PROPS:
            changeSpell(front, object);
            break;
        case IDD_SCHOLAR_PROPS:
            changeRadio(front, IDC_RANDOM_REWARD_RADIO, object);
            // The reward is saved beside its kind, and may have the same number.
            ++m_more;
            break;
        case IDD_ABANDONED_MINE_PROPS:
            changeResource(front, object);
            break;
        case IDD_RANDOM_GENERATOR_PROPS:
        case IDD_RANDOMLY_ALIGNED_GENERATOR_PROPS:
        case IDD_RANDOMLY_LEVELED_GENERATOR_PROPS:
            changeItem(panel(front, IDD_RANDOM_GENERATOR_OWNER), IDC_OWNER_COMBO, object);
            break;
        default:
            changeTown(front, object);
            break;
        }
        press(front, IDOK);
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

    void changeRadio(Dialog& dialog, i32 firstId, const std::string& object)
    {
        const std::vector<Button*> group = dialog.get<Button>(firstId).group();
        const i32 to = other(object, dialog.radio(firstId), static_cast<i32>(group.size()));
        press(dialog, group[static_cast<size_t>(to)]->id());
        ++m_bytes;
    }

    void changeItem(Dialog& dialog, i32 id, const std::string& object)
    {
        const auto& items = dialog.get<ItemControl>(id);
        choose(dialog, id, other(object, items.selected(), items.count()));
        ++m_bytes;
    }

    // The lowest bit.
    void changeNumber(Dialog& dialog, i32 id)
    {
        type(dialog, id, std::to_string(std::stoi(dialog.control(id).text()) ^ 1));
        ++m_bytes;
    }

    // The first letter.
    void changeMessage(Dialog& dialog, const std::string& object)
    {
        std::string text = dialog.control(IDC_SIGN_MESSAGE_EDIT).text();
        if (text.empty())
            return;
        const i32 old = first(object, text.front());
        text.front() = static_cast<char>(old != text.front() ? old : old == 'x' ? 'y' : 'x');
        type(dialog, IDC_SIGN_MESSAGE_EDIT, text);
        ++m_bytes;
    }

    // The first skill that is off. The one before the last would take the
    // place of the last.
    void changeSkill(CheckList& skills, const std::string& object)
    {
        if (!skills.isItemEnabled(0))
            return;
        i32 index = 0;
        while (index + 1 < skills.count() && skills.check(index))
            ++index;
        skills.toggle(first(object, index));
        ++m_bytes;
    }

    void changeResource(Dialog& dialog, const std::string& object)
    {
        i32 id = IDC_RES2_CHECK;
        for (const i32 next : { IDC_RES3_CHECK, IDC_RES4_CHECK, IDC_RES5_CHECK, IDC_RES6_CHECK, IDC_RES7_CHECK })
            if (dialog.get<Button>(id).check())
                id = next;
        press(dialog, first(object, id));
        ++m_bytes;
    }

    // A random spell is the first one here, and any other the next.
    void changeSpell(Dialog& dialog, const std::string& object)
    {
        const auto& spells = dialog.get<List>(IDC_SPELL_LIST);
        const i32 to = other(object, spells.selected() + 1, spells.count() + 1);
        press(dialog, to == 0 ? IDC_RANDOM_SPELL_RADIO : IDC_CUSTOM_SPELL_RADIO);
        if (to > 0)
            choose(dialog, IDC_SPELL_LIST, to - 1);
        ++m_bytes;
    }

    // The formation of the garrison, and a bonus in each timed event.
    void changeTown(Dialog& sheet, const std::string& object)
    {
        for (i32 index = 0; index < pageCount(sheet); ++index) {
            Page& page = turnTo(sheet, index);
            if (page.id() == IDD_TOWN_PROPS_GARRISON) {
                changeRadio(page, IDC_SPREAD_RADIO, object);
            } else if (page.id() == IDD_TOWN_PROPS_TIMED_EVENTS) {
                for (i32 event = 0; event < page.get<List>(IDC_TOWN_EVENTS_LIST).count(); ++event) {
                    m_script.then([this](Dialog& front) { changeEvent(front); });
                    choose(page, IDC_TOWN_EVENTS_LIST, event);
                    press(page, IDC_EVENTS_EDIT_BUTTON);
                }
            }
        }
    }

    void changeEvent(Dialog& sheet)
    {
        for (i32 index = 0; index < pageCount(sheet); ++index) {
            Page& page = turnTo(sheet, index);
            if (page.id() == IDD_EDIT_TOWN_EVENT_CREATURES)
                changeNumber(page, IDC_QTY_EDIT1);
        }
        press(sheet, IDOK);
    }

    Script& m_script;
    std::map<std::string, i32> m_first;
    i32 m_bytes = 0;
    i32 m_more = 0;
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
        const std::string saved = unpackedBytes(map);
        Rewrite rewrite(script);
        const auto pass = [&] {
            for (const TMapObjectRef& ref : objectsOf(map)) {
                const std::string object = nameOf(map, ref);
                edit(map, ref, script, [&](Dialog& front) { rewrite(front, object); });
            }
        };
        pass();
        const std::string changed = unpackedBytes(map);
        const i32 expected = rewrite.takeBytes();
        const i32 more = rewrite.takeMore();
        changes += expected;
        check(changed.size() == saved.size(), name + " keeps its size");
        const i32 different = differentBytes(saved, changed);
        if (different < expected || different > expected + more)
            fail("%s: %d bytes changed and not %d", name.c_str(), different, expected);
        pass();
        checkSame(saved, unpackedBytes(map), name + " changed back");
    });
    std::printf("%6d bytes changed and changed back\n", changes);
}

// --- Captions and pictures ---------------------------------------------------------

// Lists every text of the dialogs that does not fit, for all objects.
void captions()
{
    const std::unique_ptr<WindowPainter> window = openWindow("Dialogs", 1100, 820);
    Player script(window.get());
    Desktop desktop(script, kMapEditorResources);
    std::set<std::string> found;
    i32 looks = 0;
    Walk walk(script, [&](Dialog& front, Dialog&) {
        ++looks;
        for (const Misfit& misfit : misfits(front))
            found.insert(std::to_string(misfit.control->parent() ? misfit.control->parent()->id() : 0) + " "
                         + std::to_string(misfit.control->id()) + ": \"" + misfit.text + "\" needs "
                         + std::to_string(misfit.needed) + " and has " + std::to_string(misfit.room));
    });
    forEachMap([&](const std::string& name, TGameMap& map) {
        for (const TMapObjectRef& ref : objectsOf(map))
            edit(map, ref, script, std::ref(walk));
    });
    for (const std::string& misfit : found)
        fail("dialog %s", misfit.c_str());
    std::printf("%6d dialogs and pages looked at\n", looks);
}
// Whether a dialog or page shows more than its empty state.
bool isRich(Dialog& part)
{
    const auto isOn = [&part](i32 id) { return part.get<Button>(id).check() != 0; };
    switch (part.id()) {
    case IDD_TOWN_PROPS_GENERAL:
        return isOn(IDC_CUSTOMIZE_CHECK) && !part.control(IDC_VISITING_HERO_NAME_STATIC).text().empty();
    case IDD_TOWN_PROPS_GARRISON:
        return isOn(IDC_CUSTOMIZE_CHECK) && !panel(part, IDD_ARMY).control(IDC_QTY_EDIT2).text().empty();
    case IDD_TOWN_PROPS_BUILDINGS:
        return isOn(IDC_CUSTOMIZE_CHECK);
    case IDD_TOWN_PROPS_TIMED_EVENTS:
        return part.get<List>(IDC_TOWN_EVENTS_LIST).count() > 2;
    case IDD_EDIT_TIMED_EVENT_GENERAL:
        return part.control(IDC_MESSAGE_EDIT).text().size() > 100;
    case IDD_EDIT_TIMED_EVENT_RESOURCES:
        return panel(part, IDD_RESOURCE_QUANTITIES).control(IDC_RESOURCE7_EDIT).text() != "0";
    case IDD_EDIT_TOWN_EVENT_CREATURES:
        return part.control(IDC_QTY_EDIT1).text() != "0";
    case IDD_SIGN_PROPS:
        return !part.control(IDC_SIGN_MESSAGE_EDIT).text().empty();
    case IDD_SHRINE_PROPS:
        return isOn(IDC_CUSTOM_SPELL_RADIO);
    case IDD_SCHOLAR_PROPS:
        return !isOn(IDC_RANDOM_REWARD_RADIO);
    case IDD_FLAGGABLE_PROPS:
        return !isOn(IDC_NONE_RADIO);
    default:
        return true;
    }
}

// Writes a picture of each dialog and page, one with much in it and one with
// little.
void pictures(const std::string& folder)
{
    const std::unique_ptr<WindowPainter> window = openWindow("Dialogs", 1100, 820);
    Player script(window.get());
    Desktop desktop(script, kMapEditorResources);
    std::set<std::string> taken;
    std::string where;
    Walk walk(script, [&](Dialog& front, Dialog& part) {
        std::string name = kMapEditorResources.dialog(part.id()).name + std::string(isRich(part) ? "_rich" : "_poor");
        if (part.find(IDC_ALIGNMENT_COMBO) && part.control(IDC_ALIGNMENT_COMBO).isVisible())
            name += "_random";
        if (!taken.insert(name).second)
            return;
        // Dear ImGui is done with a new window after a few pictures.
        for (i32 picture = 0; picture < 4; ++picture)
            window->paint(desktop, false);
        check(window->savePicture(folder + "/" + name + ".png", &front), name + " is written");
        std::printf("%s: %s\n", name.c_str(), where.c_str());
    });
    forEachMap([&](const std::string& name, TGameMap& map) {
        for (const TMapObjectRef& ref : objectsOf(map)) {
            where = name + ", " + nameOf(map, ref);
            edit(map, ref, script, std::ref(walk));
        }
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
            towns_test::unchanged();
        else if (test == "rewritten")
            towns_test::rewritten();
        else if (test == "captions")
            towns_test::captions();
        else if (test == "pictures" && argc > 2)
            towns_test::pictures(argv[2]);
        else if (test == "edits")
            towns_test::edits();
        else
            fail("no test %s", test.c_str());
    });
}
