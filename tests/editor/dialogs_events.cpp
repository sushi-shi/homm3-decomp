#include "../dialogs/Hand.h"
#include "dialogs_events.h"

#include <cstdio>
#include <map>
#include <set>

#include "Dialogs/Layout.h"
#include "Dialogs/WindowPainter.h"
#include "Editor/ArtifactPropsSheet.h"
#include "Editor/BlackBoxPropsSheet.h"
#include "Editor/Event.h"
#include "Editor/EventPropsSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/MonsterPropsSheet.h"
#include "Editor/ResourcePropsSheet.h"
#include "Editor/Resources.h"
#include "Editor/SpellScrollPropsSheet.h"

using namespace dialogs;
using map_test::check;
using map_test::checkSame;
using map_test::fail;
using map_test::unpackedBytes;

namespace events_test {

// --- Opening an object's properties ------------------------------------------

template <class SheetClass>
bool EditContext::open(Kind kind, SheetClass&& sheet)
{
    m_kind = kind;
    m_script.then(m_step);
    sheet.run();
    if (!m_script.isDone())
        throw std::logic_error("the sheet closed too soon");
    return sheet.wasModified();
}

bool EditContext::onEditProperties(TEvent* object, TGameMap* map, bool, u32)
{
    TPlayerMask availablePlayers;
    for (u32 player = 0; player < kNumPlayers; ++player)
        availablePlayers[player] = map->isPlayerPresent(TPlayer(player));
    return open(Kind::Event, TEventPropsSheet(object, availablePlayers, map->getVersion()));
}

bool EditContext::onEditProperties(TBlackBox* object, TGameMap* map, bool, u32)
{
    return open(Kind::Box, TBlackBoxPropsSheet(object, map->getVersion()));
}

bool EditContext::onEditProperties(TMonster* object, TGameMap* map, bool, u32)
{
    return open(Kind::Monster, TMonsterPropsSheet(object, map->getVersion()));
}

bool EditContext::onEditProperties(TGameArtifact* object, TGameMap* map, bool, u32)
{
    return open(Kind::Artifact, TArtifactPropsSheet(object, map->getVersion()));
}

bool EditContext::onEditProperties(TSpellScroll* object, TGameMap* map, bool, u32)
{
    return open(Kind::Scroll, TSpellScrollPropsSheet(object, map->getVersion()));
}

bool EditContext::onEditProperties(TGameResource* object, TGameMap* map, bool, u32)
{
    return open(Kind::Resource, TResourcePropsSheet(object, map->getVersion()));
}

std::vector<TMapObjectRef> objectsOf(const TGameMap& map)
{
    std::vector<TMapObjectRef> objects;
    for (const bool secondLayer : { false, true }) {
        if (secondLayer && !map.isTwoLayer())
            continue;
        const TGameMap::TLayer& layer = map.getLayer(secondLayer);
        for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id) {
            const TGameObject* object = layer.getPObject(*id);
            if (dynamic_cast<const TTreasure*>(object) || dynamic_cast<const TMonster*>(object))
                objects.push_back(TMapObjectRef(secondLayer, *id));
        }
    }
    return objects;
}

std::string nameOf(const TGameMap& map, const TMapObjectRef& ref)
{
    const TTilePoint place = map.getObjectLoc(ref);
    return map.getPObject(ref)->getTypeName().bytes() + " at " + std::to_string(place.x()) + "," + std::to_string(place.y())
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

i32 pageCount(Dialog& sheet)
{
    return static_cast<i32>(dynamic_cast<Sheet&>(sheet).pages().size());
}

Page& turnTo(Dialog& dialog, i32 index)
{
    Sheet& sheet = dynamic_cast<Sheet&>(dialog);
    while (sheet.activePage() != sheet.pages().at(static_cast<size_t>(index)))
        sheet.pressKey({ Key::Tab, kControl });
    return *sheet.activePage();
}

Dialog& turnToCategory(Page& contents, i32 category)
{
    choose(contents, IDC_CATEGORY_COMBO, category);
    for (Control* control : contents.children())
        if (control->kind() == dialogs::Kind::Panel && control->isVisible())
            return static_cast<Dialog&>(*control);
    throw std::logic_error("no panel is in sight");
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

// --- Every object of every map ----------------------------------------------------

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

// The lists of the contents page and the button that opens the dialog of
// the selected entry.
struct ContentsList {
    i32 list;
    i32 editButton;
    const char* name;
};
const std::map<i32, ContentsList> kContentsLists = {
    { IDD_SECONDARY_SKILLS_CONTENTS, { IDC_SEC_SKILLS_LIST, IDC_SEC_SKILLS_EDIT_BUTTON, "skills in them" } },
    { IDD_ARTIFACTS_CONTENTS, { IDC_ARTIFACT_LIST, IDC_ARTIFACTS_EDIT_BUTTON, "artifacts in them" } },
    { IDD_SPELLS_CONTENTS, { IDC_SPELL_LIST, IDC_SPELLS_EDIT_BUTTON, "spells in them" } },
    { IDD_CREATURES_CONTENTS, { IDC_CREATURES_LIST, IDC_CREATURES_EDIT_BUTTON, "stacks in them" } },
};

// Walks through a sheet: every page, every category of the contents and the
// dialog of every entry in their lists, and presses OK.
class Walk {
public:
    // Runs for each page and category while it is in front, and for each
    // dialog over the sheet.
    using Look = std::function<void(Dialog& front, Dialog& part)>;

    Walk(Script& script, Look look) : m_script(script), m_look(std::move(look)) {}

    void operator()(Dialog& front)
    {
        for (i32 index = 0; index < pageCount(front); ++index) {
            Page& page = turnTo(front, index);
            if (page.id() != IDD_BLACK_BOX_PROPS_CONTENTS) {
                m_look(front, page);
                continue;
            }
            for (i32 category = 0; category < page.get<Combo>(IDC_CATEGORY_COMBO).count(); ++category) {
                Dialog& panel = turnToCategory(page, category);
                const auto list = kContentsLists.find(panel.id());
                if (list != kContentsLists.end())
                    openEntries(panel, list->second);
                m_look(front, panel);
            }
        }
        press(front, IDOK);
    }

    // How often each dialog over the sheets was opened.
    const std::map<std::string, i32>& opened() const { return m_opened; }

private:
    void openEntries(Dialog& panel, const ContentsList& contents)
    {
        const auto& list = panel.get<List>(contents.list);
        for (i32 index = 0; index < list.count(); ++index) {
            const std::string text = list.itemText(index).bytes();
            choose(panel, contents.list, index);
            m_script.then([this](Dialog& front) {
                m_look(front, front);
                press(front, IDOK);
            });
            press(panel, contents.editButton);
            check(list.selected() == index && list.itemText(index).bytes() == text, text + " stays in its place");
            ++m_opened[contents.name];
        }
    }

    Script& m_script;
    Look m_look;
    std::map<std::string, i32> m_opened;
};

const std::map<Kind, const char*> kKindNames = {
    { Kind::Event, "events" },
    { Kind::Box, "Pandora's boxes" },
    { Kind::Monster, "monsters" },
    { Kind::Artifact, "artifacts" },
    { Kind::Scroll, "spell scrolls" },
    { Kind::Resource, "resources" },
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
            if (edit(map, ref, script, std::ref(walk), &kind))
                fail("%s: OK changed the %s", name.c_str(), nameOf(map, ref).c_str());
            ++counts[kind];
        }
        checkSame(saved, unpackedBytes(map), name);
    });
    for (const auto& [kind, count] : counts)
        std::printf("%6d %s\n", count, kKindNames.at(kind));
    for (const auto& [name, count] : walk.opened())
        std::printf("%6d %s\n", count, name.c_str());
}

// --- Every object changed and changed back ---------------------------------------

// Changes controls of a sheet and notes how to change them back.
class Hand {
public:
    // Where a control is: a page, and on the contents page a category.
    struct Place {
        i32 page;
        i32 category = -1;
    };
    using Undo = std::vector<Step>;

    Hand(Dialog& sheet, Undo& undo) : m_sheet(sheet), m_undo(undo) {}

    Dialog& at(const Place& place) { return at(m_sheet, place); }

    void type(const Place& place, i32 id, const std::string& text)
    {
        const auto old = at(place).control(id).text();
        dialogs::type(at(place), id, utf8::Text::fromBytes(text));
        m_undo.push_back([=](Dialog& sheet) { dialogs::type(at(sheet, place), id, old); });
    }

    // Chooses another item and returns its number.
    intptr_t choose(const Place& place, i32 id, i32 index)
    {
        const auto& items = at(place).get<ItemControl>(id);
        const i32 old = items.selected();
        if (old == index)
            index = old + 1;
        dialogs::choose(at(place), id, index);
        m_undo.push_back([=](Dialog& sheet) { dialogs::choose(at(sheet, place), id, old); });
        return items.itemData(index);
    }

    // The next radio button of a group, or the first after the last.
    i32 nextRadio(const Place& place, i32 firstId)
    {
        const std::vector<Button*> group = at(place).get<Button>(firstId).group();
        const i32 old = at(place).radio(firstId);
        const i32 index = (old + 1) % static_cast<i32>(group.size());
        press(at(place), group[static_cast<size_t>(index)]->id());
        const i32 oldId = group[static_cast<size_t>(old)]->id();
        m_undo.push_back([=](Dialog& sheet) { press(at(sheet, place), oldId); });
        return index;
    }

    // A check box.
    void turn(const Place& place, i32 id)
    {
        press(at(place), id);
        m_undo.push_back([=](Dialog& sheet) { press(at(sheet, place), id); });
    }

    void undoWith(const Step& step) { m_undo.push_back(step); }

    static Dialog& at(Dialog& sheet, const Place& place)
    {
        Page& page = turnTo(sheet, place.page);
        return place.category == -1 ? page : turnToCategory(page, place.category);
    }

private:
    Dialog& m_sheet;
    Undo& m_undo;
};

enum { kGeneral, kGuardians, kContents, kTreasure = 1 };

// Makes the same changes twice for an object, with the controls of its sheet and
// with the functions of the model.
class Rewrite {
public:
    Rewrite(Script& script, Dialog& sheet, Hand::Undo& undo) : m_script(script), m_hand(sheet, undo) {}

    void operator()(TGameObject* object)
    {
        if (auto* monster = dynamic_cast<TMonster*>(object)) {
            changeMonster(*monster);
            return;
        }
        auto& treasure = dynamic_cast<TTreasure&>(*object);
        changeMessage(treasure);
        changeGuardians(treasure);
        if (auto* resource = dynamic_cast<TGameResource*>(object))
            changeQuantity(*resource, 777);
        if (auto* scroll = dynamic_cast<TSpellScroll*>(object))
            scroll->setSpell(SpellID(m_hand.choose({ kGeneral }, IDC_SCROLL_SPELL_COMBO, 9)));
        if (auto* box = dynamic_cast<TBlackBox*>(object))
            changeContents(*box->getPContents());
        if (auto* event = dynamic_cast<TEvent*>(object))
            changeEvent(*event);
    }

private:
    template <class Object>
    void changeMessage(Object& object)
    {
        m_hand.type({ kGeneral }, IDC_MESSAGE_EDIT, "One\r\nTwo");
        object.setMessage("One\nTwo");
    }

    template <class Object>
    void changeQuantity(Object& object, i32 quantity)
    {
        if (object.getQuantity() == 0) {
            press(m_hand.at({ kGeneral }), IDC_CUSTOM_QTY_RADIO);
            m_hand.undoWith([](Dialog& sheet) { press(turnTo(sheet, kGeneral), IDC_RANDOM_QTY_RADIO); });
        }
        m_hand.type({ kGeneral }, IDC_QUANTITY_EDIT, std::to_string(quantity));
        object.setQuantity(quantity);
    }

    void changeMonster(TMonster& monster)
    {
        changeMessage(monster);
        changeQuantity(monster, 1234);
        monster.setDisposition(TMonster::TDisposition(m_hand.nextRadio({ kGeneral }, IDC_COMPLIANT_RADIO)));
        m_hand.turn({ kGeneral }, IDC_NEVER_GROWS_CHECK);
        monster.setBNeverGrows(!monster.getBNeverGrows());
        m_hand.turn({ kGeneral }, IDC_NEVER_FLEES_CHECK);
        monster.setBNeverFlees(!monster.getBNeverFlees());
        m_hand.type({ kTreasure }, IDC_RESOURCE1_EDIT, "31");
        monster.setResourceQuantity(eResourceWood, 31);
        m_hand.type({ kTreasure }, IDC_RESOURCE7_EDIT, "99999");
        monster.setResourceQuantity(eResourceGold, 99999);
        monster.setArtifact(TArtifact(m_hand.choose({ kTreasure }, IDC_ARTIFACT_COMBO, 20)));
    }

    // Another quantity of the first stack, or a stack where there is none.
    void changeGuardians(TTreasure& treasure)
    {
        if (!treasure.getBCustomGuardians())
            m_hand.turn({ kGuardians }, IDC_CUSTOMIZE_CHECK);
        TArmy army = treasure.getGuardians();
        const auto inArmy = [](const Step& step) {
            return [step](Dialog& sheet) { step(turnTo(sheet, kGuardians).get<Dialog>(IDD_ARMY)); };
        };
        Dialog& panel = m_hand.at({ kGuardians }).get<Dialog>(IDD_ARMY);
        if (army[0].getCreatureType() == eCreatureNone) {
            choose(panel, IDC_TYPE_COMBO1, 40);
            m_hand.undoWith(inArmy([](Dialog& dialog) { choose(dialog, IDC_TYPE_COMBO1, 0); }));
            const auto& types = panel.get<Combo>(IDC_TYPE_COMBO1);
            army[0].setCreatureType(TCreatureType(types.itemData(types.selected())));
        }
        const auto old = panel.control(IDC_QTY_EDIT1).text();
        type(panel, IDC_QTY_EDIT1, "250");
        m_hand.undoWith(inArmy([old](Dialog& dialog) { type(dialog, IDC_QTY_EDIT1, old); }));
        army[0].setQuantity(250);
        treasure.setBCustomGuardians(true);
        treasure.setGuardians(army);
    }

    void changeEvent(TEvent& event)
    {
        m_hand.turn({ kGeneral }, IDC_EVENT_COMPUTER_CHECK);
        event.setBAllowComputer(!event.getBAllowComputer());
        m_hand.turn({ kGeneral }, IDC_EVENT_CANCEL_CHECK);
        event.setBCancelAfterVisit(!event.getBCancelAfterVisit());
        const i32 ids[kNumPlayers] = { IDC_EVENT_PLAYER1_CHECK, IDC_EVENT_PLAYER2_CHECK, IDC_EVENT_PLAYER3_CHECK,
                                       IDC_EVENT_PLAYER4_CHECK, IDC_EVENT_PLAYER5_CHECK, IDC_EVENT_PLAYER6_CHECK,
                                       IDC_EVENT_PLAYER7_CHECK, IDC_EVENT_PLAYER8_CHECK };
        for (u32 player = 0; player < kNumPlayers; ++player) {
            if (!m_hand.at({ kGeneral }).control(ids[player]).isUsable())
                continue;
            m_hand.turn({ kGeneral }, ids[player]);
            event.setBAllowPlayer(TPlayer(player), !event.getBAllowPlayer(TPlayer(player)));
        }
    }

    // One value or one more entry in each category.
    void changeContents(TBlackBox::TContents& contents)
    {
        enum { kExperience, kMana, kMorale, kLuck, kResources, kPrimarySkills, kSecondarySkills, kArtifacts, kSpells, kCreatures };
        static const i32 kBonuses[] = { 0, 1, 2, 3, -1, -2, -3 };
        m_hand.type({ kContents, kExperience }, IDC_EXPERIENCE_BONUS_EDIT, "12345678");
        contents.setExperienceBonus(12345678);
        m_hand.type({ kContents, kMana }, IDC_MANA_BONUS_EDIT, "321");
        contents.setManaBonus(m_hand.nextRadio({ kContents, kMana }, IDC_GIVE_MANA_RADIO) == 0 ? 321 : -321);
        contents.setMoraleBonus(kBonuses[m_hand.nextRadio({ kContents, kMorale }, IDC_NONE_RADIO)]);
        contents.setLuckBonus(kBonuses[m_hand.nextRadio({ kContents, kLuck }, IDC_NONE_RADIO)]);

        Dialog& resources = m_hand.at({ kContents, kResources }).get<Dialog>(IDD_RESOURCE_QUANTITIES);
        const auto gems = resources.control(IDC_RESOURCE6_EDIT).text();
        type(resources, IDC_RESOURCE6_EDIT, "44");
        m_hand.undoWith([gems](Dialog& sheet) {
            type(Hand::at(sheet, { kContents, kResources }).get<Dialog>(IDD_RESOURCE_QUANTITIES), IDC_RESOURCE6_EDIT, gems);
        });
        TResourceQuantities quantities = contents.getResourceQuantities();
        quantities.set(eResourceGems, quantities.get(eResourceGems) < 0 ? -44 : 44);
        contents.setResourceQuantities(quantities);

        m_hand.type({ kContents, kPrimarySkills }, IDC_KNOWLEDGE_EDIT, "9");
        TPrimarySkillBonuses primarySkills = contents.getPrimarySkillBonuses();
        primarySkills.set(ePriSkillKnowledge, 9);
        contents.setPrimarySkillBonuses(primarySkills);

        if (contents.getSecondarySkills().size() < TBlackBox::TContents::s_kMaxSecSkills) {
            std::vector<TSecondarySkillRecord> skills = contents.getSecondarySkills();
            add({ kContents, kSecondarySkills }, IDC_SEC_SKILLS_LIST, IDC_SEC_SKILLS_ADD_BUTTON,
                IDC_SEC_SKILLS_REMOVE_BUTTON, [&skills](Dialog& front) {
                    choose(front, IDC_TYPE_COMBO, 3);
                    press(front, IDC_EXPERT_RADIO);
                    skills.push_back(TSecondarySkillRecord(TSecondarySkill(front.get<Combo>(IDC_TYPE_COMBO).itemData(3)),
                                                           eMasteryExpert));
                });
            contents.setSecondarySkills(skills);
        }
        std::vector<TArtifact> artifacts = contents.getArtifacts();
        add({ kContents, kArtifacts }, IDC_ARTIFACT_LIST, IDC_ARTIFACTS_ADD_BUTTON, IDC_ARTIFACTS_REMOVE_BUTTON,
            [&artifacts](Dialog& front) {
                choose(front, IDC_ARTIFACT_LIST, 12);
                artifacts.push_back(TArtifact(front.get<List>(IDC_ARTIFACT_LIST).itemData(12)));
            });
        contents.setArtifacts(artifacts);
        if (m_hand.at({ kContents, kSpells }).control(IDC_SPELLS_ADD_BUTTON).isUsable()) {
            std::vector<SpellID> spells = contents.getSpells();
            add({ kContents, kSpells }, IDC_SPELL_LIST, IDC_SPELLS_ADD_BUTTON, IDC_SPELLS_REMOVE_BUTTON,
                [&spells](Dialog& front) {
                    choose(front, IDC_SPELL_LIST, 0);
                    spells.push_back(SpellID(front.get<List>(IDC_SPELL_LIST).itemData(0)));
                });
            contents.setSpells(spells);
        }
        if (contents.getCreatureStacks().size() < TBlackBox::TContents::s_kMaxCreatureStacks) {
            std::vector<TCreatureStack> stacks = contents.getCreatureStacks();
            add({ kContents, kCreatures }, IDC_CREATURES_LIST, IDC_CREATURES_ADD_BUTTON, IDC_CREATURES_REMOVE_BUTTON,
                [&stacks](Dialog& front) {
                    choose(front, IDC_TYPE_COMBO, 77);
                    type(front, IDC_STACK_QUANTITY_EDIT, "9999");
                    stacks.push_back(TCreatureStack(TCreatureType(front.get<Combo>(IDC_TYPE_COMBO).itemData(77)), 9999));
                });
            contents.setCreatureStacks(stacks);
        }
    }

    // One more entry at the end of a list, made by the step in the dialog that
    // the button opens.
    void add(const Hand::Place& place, i32 list, i32 addButton, i32 removeButton, const Step& step)
    {
        m_script.then([&step](Dialog& front) {
            step(front);
            press(front, IDOK);
        });
        press(m_hand.at(place), addButton);
        m_hand.undoWith([=](Dialog& sheet) {
            Dialog& panel = Hand::at(sheet, place);
            choose(panel, list, panel.get<List>(list).count() - 1);
            press(panel, removeButton);
        });
    }

    Script& m_script;
    Hand m_hand;
};

// Changes something on every page of every object. The saved map must be the
// one that the model makes with the same changes. Then changes all back, which
// must give the map's own bytes.
void rewritten()
{
    Player script;
    Desktop desktop(script, kMapEditorResources);
    i32 changes = 0;
    forEachMap([&](const std::string& name, TGameMap& map) {
        const std::string saved = unpackedBytes(map);
        TGameMap expected(map);
        const std::vector<TMapObjectRef> objects = objectsOf(map);
        std::vector<Hand::Undo> undo(objects.size());
        for (size_t number = 0; number < objects.size(); ++number) {
            const TMapObjectRef& ref = objects[number];
            TGameObject* object = expected.getPLayer(ref.getBSecondLayer())->getPObject(ref.getObjectID());
            const bool changed = edit(map, ref, script, [&](Dialog& front) {
                Rewrite(script, front, undo[number])(object);
                press(front, IDOK);
            });
            if (!changed)
                fail("%s: OK did not change the %s", name.c_str(), nameOf(map, ref).c_str());
            changes += static_cast<i32>(undo[number].size());
        }
        checkSame(unpackedBytes(expected), unpackedBytes(map), name + " changed");
        for (size_t number = 0; number < objects.size(); ++number)
            edit(map, objects[number], script, [&](Dialog& front) {
                for (auto step = undo[number].rbegin(); step != undo[number].rend(); ++step)
                    (*step)(front);
                press(front, IDOK);
            });
        checkSame(saved, unpackedBytes(map), name + " changed back");
    });
    std::printf("%6d changes made and taken back\n", changes);
}

// --- Captions and pictures ---------------------------------------------------------

// The buttons that a sheet makes itself.
void setWords(Desktop& desktop)
{
    Desktop::Words words;
    words.ok = kOKStr;
    words.cancel = kCancelStr;
    desktop.setWords(words);
}

// Lists every text of the dialogs that does not fit, for all objects.
void captions()
{
    const std::unique_ptr<WindowPainter> window = openHiddenWindow("Dialogs", { 1100, 820 });
    Player script(window.get());
    Desktop desktop(script, kMapEditorResources);
    setWords(desktop);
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
        for (const TMapObjectRef& ref : objectsOf(map))
            edit(map, ref, script, std::ref(walk));
    });
    for (const std::string& misfit : found)
        fail("dialog %s", misfit.c_str());
    std::printf("%6d pages, panels and dialogs looked at\n", looks);
}

// How much a page, panel or dialog shows, to choose the best one for a
// picture.
size_t contentsOf(Dialog& part)
{
    const auto textOf = [&part](i32 id) { return part.control(id).text(); };
    const auto isOn = [&part](i32 id) { return part.get<Button>(id).check() != 0; };
    switch (part.id()) {
    case IDD_EVENT_PROPS_GENERAL:
    case IDD_BLACK_BOX_PROPS_GENERAL:
    case IDD_ARTIFACT_PROPS_GENERAL:
    case IDD_SPELL_SCROLL_PROPS_GENERAL:
        return textOf(IDC_MESSAGE_EDIT).size();
    case IDD_MONSTER_PROPS_GENERAL:
    case IDD_RESOURCE_PROPS_GENERAL:
        return (isOn(IDC_CUSTOM_QTY_RADIO) ? 1000 : 0) + textOf(IDC_MESSAGE_EDIT).size();
    case IDD_MONSTER_PROPS_TREASURE:
        return static_cast<size_t>(part.get<Combo>(IDC_ARTIFACT_COMBO).selected() != 0) + (textOf(IDC_RESOURCE1_EDIT) != "0")
               + (textOf(IDC_RESOURCE7_EDIT) != "0");
    case IDD_TREASURE_PROPS_GUARDIANS: {
        const auto& army = part.get<Dialog>(IDD_ARMY);
        size_t stacks = 0;
        for (const i32 id : { IDC_QTY_EDIT1, IDC_QTY_EDIT2, IDC_QTY_EDIT3, IDC_QTY_EDIT4, IDC_QTY_EDIT5, IDC_QTY_EDIT6,
                              IDC_QTY_EDIT7 })
            stacks += !army.control(id).text().empty();
        return stacks;
    }
    case IDD_EXPERIENCE_BONUS:
        return textOf(IDC_EXPERIENCE_BONUS_EDIT) != "0";
    case IDD_MANA_BONUS:
        return textOf(IDC_MANA_BONUS_EDIT) != "0";
    case IDD_MORALE_BONUS:
    case IDD_LUCK_BONUS:
        return !isOn(IDC_NONE_RADIO);
    case IDD_RESOURCES_CONTENTS:
        return part.get<Dialog>(IDD_RESOURCE_QUANTITIES).control(IDC_RESOURCE7_EDIT).text() != "0";
    case IDD_PRIMARY_SKILL_BONUSES:
        return textOf(IDC_ATTACK_EDIT) != "0" || textOf(IDC_KNOWLEDGE_EDIT) != "0";
    default: {
        const auto list = kContentsLists.find(part.id());
        return list == kContentsLists.end() ? 1 : static_cast<size_t>(part.get<List>(list->second.list).count());
    }
    }
}

// Writes a picture of each page, panel and dialog, of the object that shows
// the most in it.
void pictures(const std::string& folder)
{
    const std::unique_ptr<WindowPainter> window = openHiddenWindow("Dialogs", { 1100, 820 });
    Player script(window.get());
    Desktop desktop(script, kMapEditorResources);
    setWords(desktop);
    std::map<std::string, size_t> most;
    std::map<std::string, std::string> places;
    std::string where;
    Walk walk(script, [&](Dialog& front, Dialog& part) {
        const std::string name = std::string(kMapEditorResources.dialog(part.id()).name.bytes());
        const size_t contents = contentsOf(part);
        const auto shown = most.find(name);
        if (shown != most.end() && shown->second >= contents)
            return;
        most[name] = contents;
        places[name] = where;
        // Dear ImGui is done with a new window after a few pictures.
        for (i32 picture = 0; picture < 4; ++picture)
            window->paint(desktop, false);
        check(window->savePicture(utf8::Text::fromBytes(folder + "/" + name + ".png"), &front), name + " is written");
    });
    forEachMap([&](const std::string& name, TGameMap& map) {
        for (const TMapObjectRef& ref : objectsOf(map)) {
            where = name + ", " + nameOf(map, ref);
            edit(map, ref, script, std::ref(walk));
        }
    });
    for (const auto& [name, place] : places)
        std::printf("%s: %s\n", name.c_str(), place.c_str());
}

}

}

i32 main(i32 argc, char** argv)
{
    using namespace events_test;
    const std::string test = argc > 1 ? argv[1] : "";
    return map_test::runTest([&] {
        map_test::startEditor();
        if (test == "unchanged")
            unchanged();
        else if (test == "rewritten")
            rewritten();
        else if (test == "captions")
            captions();
        else if (test == "pictures" && argc > 2)
            pictures(argv[2]);
        else if (test == "edits")
            edits();
        else
            fail("no test %s", test.c_str());
    });
}
