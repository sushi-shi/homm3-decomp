// Each sheet of the group played through on an object of a shipped map: once
// with Cancel, after which the map must be the same, and once with OK.
#include "dialogs_events.h"

#include <cstdio>

#include "artifact.h"
#include "Editor/Event.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Resources.h"
#include "Editor/resource.h"

using namespace dialogs;
using map_test::check;
using map_test::checkSame;
using map_test::kFixesBugs;
using map_test::unpackedBytes;

namespace events_test {
namespace {

enum { kGeneral, kGuardians, kContents, kTreasure = 1 };
enum { kExperience, kMana, kMorale, kLuck, kResources, kPrimarySkills, kSecondarySkills, kArtifacts, kSpells, kCreatures };

bool isUsable(Dialog& dialog, i32 id)
{
    return dialog.control(id).isUsable();
}

std::string textOf(Dialog& dialog, i32 id)
{
    return dialog.control(id).text().bytes();
}

bool isChecked(Dialog& dialog, i32 id)
{
    return dialog.get<Button>(id).check() != 0;
}

intptr_t chosen(Dialog& dialog, i32 id)
{
    const auto& items = dialog.get<ItemControl>(id);
    return items.itemData(items.selected());
}

bool cannotType(Dialog& dialog, i32 id, const std::string& text)
{
    try {
        type(dialog, id, utf8::Text::fromBytes(text));
    } catch (const std::logic_error&) {
        return true;
    }
    return false;
}

void leave(Dialog& dialog)
{
    dialog.root().setFocus(nullptr);
}

// An object of the first shipped map that has one like it.
class Subject {
public:
    using Wanted = std::function<bool(const TGameMap& map, const TGameObject& object)>;

    Subject(Script& script, const std::string& name, const Wanted& wanted) : m_script(script), m_name(name)
    {
        for (const std::string& file : map_test::installedMaps()) {
            m_map = map_test::load(file);
            const TGameMap& map = *m_map;
            for (const TMapObjectRef& ref : objectsOf(map))
                if (wanted(map, *map.getPObject(ref))) {
                    m_ref = ref;
                    return;
                }
        }
        throw std::runtime_error("no shipped map has " + name);
    }

    const TGameMap& map() const { return *m_map; }
    template <class T>
    const T& object() const
    {
        return dynamic_cast<const T&>(*map().getPObject(m_ref));
    }
    // To give the object what no dialog can.
    template <class T>
    T& model()
    {
        return dynamic_cast<T&>(*m_map->getPLayer(m_ref.getBSecondLayer())->getPObject(m_ref.getObjectID()));
    }

    // The step first with Cancel and then with OK.
    void change(const Step& step)
    {
        const std::string before = unpackedBytes(*m_map);
        const bool changed = edit(*m_map, m_ref, m_script, [&step](Dialog& front) {
            step(front);
            press(front, IDCANCEL);
        });
        check(!changed, m_name + ": Cancel keeps the object");
        checkSame(before, unpackedBytes(*m_map), m_name + " after Cancel");
        check(confirm([&step](Dialog& front) {
                  step(front);
                  press(front, IDOK);
              }),
              m_name + ": OK changes the object");
        check(unpackedBytes(*m_map) != before, m_name + " is another in the file");
    }

    // The step closes the sheet.
    bool confirm(const Step& step) { return edit(*m_map, m_ref, m_script, step); }

    // OK after a look at every page keeps the map.
    void keep(const Step& look)
    {
        const std::string before = unpackedBytes(*m_map);
        const bool changed = confirm([&look](Dialog& front) {
            for (i32 index = 0; index < pageCount(front); ++index)
                turnTo(front, index);
            look(front);
            press(front, IDOK);
        });
        check(!changed, m_name + ": OK keeps the object");
        checkSame(before, unpackedBytes(*m_map), m_name + " after OK");
    }

private:
    Script& m_script;
    std::string m_name;
    std::auto_ptr<TGameMap> m_map;
    TMapObjectRef m_ref;
};

template <class T>
Subject::Wanted anyWith(std::function<bool(const TGameMap& map, const T& object)> wanted)
{
    return [wanted](const TGameMap& map, const TGameObject& object) {
        const auto* found = dynamic_cast<const T*>(&object);
        return found && wanted(map, *found);
    };
}

// One of a version of the game that its map says nothing about.
template <class T>
Subject::Wanted plain(EGameVersion version)
{
    return anyWith<T>([version](const TGameMap& map, const T& object) {
        return map.getVersion() == version && !object.isCustomized();
    });
}

// --- The pages that several sheets have --------------------------------------------

// A message of two lines, and the first game's limit.
void message(Script& script)
{
    const auto play = [](Subject& subject, bool firstGame) {
        subject.change([firstGame](Dialog& front) {
            Page& page = turnTo(front, kGeneral);
            check(textOf(page, IDC_MESSAGE_EDIT).empty(), "there is no message yet");
            check(cannotType(page, IDC_MESSAGE_EDIT, std::string(TTreasure::s_kMaxMessageLen + 1, 'x')) == firstGame,
                  "only messages of the first game have a limit");
            type(page, IDC_MESSAGE_EDIT, "A guard\r\n\r\nsleeps.");
        });
    };
    Subject artifact(script, "an artifact", plain<TGameArtifact>(GAME_VERSION_SOD));
    play(artifact, false);
    check(artifact.object<TGameArtifact>().getMessage() == "A guard\n\nsleeps.", "the artifact's message");
    artifact.keep([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        check(textOf(page, IDC_MESSAGE_EDIT) == "A guard\r\n\r\nsleeps.", "the edit ends lines its own way");
    });
    Subject old(script, "an artifact of the first game", plain<TGameArtifact>(GAME_VERSION_ROE));
    play(old, true);
    check(old.object<TGameArtifact>().getMessage() == "A guard\n\nsleeps.", "the message in the first game");
    Subject box(script, "a box", anyWith<TBlackBox>([](const TGameMap& map, const TBlackBox& object) {
        return object.getType() == BLACK_BOX && object.getMessage().empty() && map.getVersion() == GAME_VERSION_SOD;
    }));
    play(box, false);
    check(box.object<TBlackBox>().getMessage() == "A guard\n\nsleeps.", "the box's message");
}

void guardians(Script& script)
{
    Subject artifact(script, "an artifact without guardians", plain<TGameArtifact>(GAME_VERSION_SOD));
    intptr_t creature = 0;
    artifact.change([&creature](Dialog& front) {
        Page& page = turnTo(front, kGuardians);
        Dialog& army = page.get<Dialog>(IDD_ARMY);
        check(!isChecked(page, IDC_CUSTOMIZE_CHECK) && !isUsable(army, IDC_TYPE_COMBO1), "no guardians");
        press(page, IDC_CUSTOMIZE_CHECK);
        check(isUsable(army, IDC_TYPE_COMBO1) && !isUsable(army, IDC_QTY_EDIT1), "an army without a stack");
        choose(army, IDC_TYPE_COMBO1, 9);
        creature = chosen(army, IDC_TYPE_COMBO1);
        type(army, IDC_QTY_EDIT1, "31");
        choose(army, IDC_TYPE_COMBO7, 1);
        check(textOf(army, IDC_QTY_EDIT7) == "1", "a new stack has one creature");
        // The army comes back as it was.
        press(page, IDC_CUSTOMIZE_CHECK);
        check(textOf(army, IDC_QTY_EDIT1).empty() && !isUsable(army, IDC_TYPE_COMBO1), "no army");
        press(page, IDC_CUSTOMIZE_CHECK);
        check(textOf(army, IDC_QTY_EDIT1) == "31", "the same army");
        step(army, IDC_QTY_SPIN1, 1);
        type(army, IDC_QTY_EDIT7, "0");
        leave(army);
        check(army.get<Combo>(IDC_TYPE_COMBO7).selected() == 0, "a stack of nobody is none");
        turnTo(front, kGeneral);
        check(isChecked(turnTo(front, kGuardians), IDC_CUSTOMIZE_CHECK), "the page keeps what it had");
    });
    const TGameArtifact& object = artifact.object<TGameArtifact>();
    check(object.getBCustomGuardians() && object.getGuardians()[0].getCreatureType() == creature
              && object.getGuardians()[0].getQuantity() == 32 && object.getGuardians()[6].getCreatureType() == eCreatureNone,
          "the guardians");
    artifact.change([](Dialog& front) { press(turnTo(front, kGuardians), IDC_CUSTOMIZE_CHECK); });
    check(!artifact.object<TGameArtifact>().getBCustomGuardians(), "no guardians again");
}

// --- Events and boxes ----------------------------------------------------------------

void eventGeneral(Script& script)
{
    Subject event(script, "an event with an absent player", anyWith<TEvent>([](const TGameMap& map, const TEvent& object) {
        return map.isPlayerPresent(TPlayer(0)) && !map.isPlayerPresent(TPlayer(7)) && !object.getBAllowComputer();
    }));
    const bool first = event.object<TEvent>().getBAllowPlayer(TPlayer(0));
    const bool last = event.object<TEvent>().getBAllowPlayer(TPlayer(7));
    const bool cancels = event.object<TEvent>().getBCancelAfterVisit();
    event.change([=](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        check(isChecked(page, IDC_EVENT_PLAYER1_CHECK) == first, "whom the event is for");
        check(!isUsable(page, IDC_EVENT_PLAYER8_CHECK) && !isChecked(page, IDC_EVENT_PLAYER8_CHECK),
              "an absent player cannot be chosen");
        type(page, IDC_MESSAGE_EDIT, "Rain.");
        press(page, IDC_EVENT_PLAYER1_CHECK);
        press(page, IDC_EVENT_COMPUTER_CHECK);
        press(page, IDC_EVENT_CANCEL_CHECK);
    });
    const TEvent& object = event.object<TEvent>();
    check(object.getMessage() == "Rain." && object.getBAllowComputer() && object.getBCancelAfterVisit() != cancels,
          "the event's message and flags");
    check(object.getBAllowPlayer(TPlayer(0)) != first && object.getBAllowPlayer(TPlayer(7)) == last,
          "its players, the absent one as before");
}

// An event of a map of a version with nothing in it.
Subject::Wanted emptyEvent(EGameVersion version)
{
    return anyWith<TEvent>([version](const TGameMap& map, const TEvent& object) {
        return map.getVersion() == version && !object.getContents().isCustomized();
    });
}

void bonuses(Script& script)
{
    Subject event(script, "an event without contents", emptyEvent(GAME_VERSION_SOD));
    event.change([](Dialog& front) {
        Page& page = turnTo(front, kContents);
        const auto& categories = page.get<Combo>(IDC_CATEGORY_COMBO);
        check(categories.count() == 10 && categories.itemText(kExperience) == kExperienceStr
                  && categories.itemText(kCreatures) == kCreaturesStr,
              "ten categories");
        Dialog& experience = turnToCategory(page, kExperience);
        check(experience.id() == IDD_EXPERIENCE_BONUS, "experience comes first");
        check(cannotType(experience, IDC_EXPERIENCE_BONUS_EDIT, "123456789"), "eight digits");
        type(experience, IDC_EXPERIENCE_BONUS_EDIT, "5000");
        step(experience, IDC_EXPERIENCE_BONUS_SPIN, 1);

        Dialog& mana = turnToCategory(page, kMana);
        check(!experience.isVisible() && mana.isVisible(), "one panel is in sight");
        check(isChecked(mana, IDC_GIVE_MANA_RADIO), "mana is given at first");
        type(mana, IDC_MANA_BONUS_EDIT, "999");
        press(mana, IDC_TAKE_MANA_RADIO);

        press(turnToCategory(page, kMorale), IDC_MINUS_TWO_RADIO);
        press(turnToCategory(page, kLuck), IDC_PLUS_THREE_RADIO);

        Dialog& resources = turnToCategory(page, kResources).get<Dialog>(IDD_RESOURCE_QUANTITIES);
        type(resources, IDC_RESOURCE3_EDIT, "12");
        press(resources, IDC_RESOURCE3_TAKE_RADIO);
        type(resources, IDC_RESOURCE7_EDIT, "99999");

        Dialog& skills = turnToCategory(page, kPrimarySkills);
        type(skills, IDC_ATTACK_EDIT, "1");
        type(skills, IDC_DEFENSE_EDIT, "2");
        step(skills, IDC_SPELL_POWER_SPIN, 1);
        step(skills, IDC_SPELL_POWER_SPIN, 1);
        step(skills, IDC_SPELL_POWER_SPIN, 1);
        type(skills, IDC_KNOWLEDGE_EDIT, "99");
        step(skills, IDC_KNOWLEDGE_SPIN, 1);
        check(textOf(skills, IDC_KNOWLEDGE_EDIT) == "99", "a skill goes up to 99");
        // The page keeps the category while another is in front.
        turnTo(front, kGeneral);
        check(chosen(turnTo(front, kContents), IDC_CATEGORY_COMBO) == kPrimarySkills, "the category stays");
    });
    const TBlackBox::TContents& contents = event.object<TEvent>().getContents();
    check(contents.getExperienceBonus() == 5001 && contents.getManaBonus() == -999, "experience and mana");
    check(contents.getMoraleBonus() == -2 && contents.getLuckBonus() == 3, "morale and luck");
    check(contents.getResourceQuantities().get(eResourceOre) == -12
              && contents.getResourceQuantities().get(eResourceGold) == 99999,
          "the resources");
    const TPrimarySkillBonuses& skills = contents.getPrimarySkillBonuses();
    check(skills.get(ePriSkillAttack) == 1 && skills.get(ePriSkillDefense) == 2 && skills.get(ePriSkillPower) == 3
              && skills.get(ePriSkillKnowledge) == 99,
          "the primary skills");
    event.keep([](Dialog& front) {
        type(turnToCategory(turnTo(front, kContents), kExperience), IDC_EXPERIENCE_BONUS_EDIT, "");
    });
    check(event.object<TEvent>().getContents().getExperienceBonus() == 5001, "no number keeps the experience");
    event.change([](Dialog& front) {
        Page& page = turnTo(front, kContents);
        Dialog& mana = turnToCategory(page, kMana);
        check(textOf(mana, IDC_MANA_BONUS_EDIT) == "999" && isChecked(mana, IDC_TAKE_MANA_RADIO), "999 are taken");
        type(mana, IDC_MANA_BONUS_EDIT, "");
        press(turnToCategory(page, kMorale), IDC_NONE_RADIO);
    });
    const TBlackBox::TContents& after = event.object<TEvent>().getContents();
    check(after.getManaBonus() == 0 && after.getMoraleBonus() == 0 && after.getLuckBonus() == 3, "no number is no mana");
}

// An entry of a list on the contents page: a skill with its mastery, a
// creature with its number, an artifact or a spell.
struct Entry {
    intptr_t type;
    i32 amount;
};
bool operator==(const Entry& left, const Entry& right)
{
    return left.type == right.type && left.amount == right.amount;
}

// The controls of a list and what the player does in the dialog of an entry:
// the item with a number, and an amount that goes with it.
struct EntryList {
    i32 category;
    i32 list;
    i32 addButton;
    i32 editButton;
    i32 removeButton;
    i32 removeAllButton;
    std::function<Entry(Dialog& front, i32 number)> pick;
    // What the dialog shows when it opens.
    std::function<Entry(Dialog& front)> shown;
};

const EntryList kSkillList = {
    kSecondarySkills,
    IDC_SEC_SKILLS_LIST,
    IDC_SEC_SKILLS_ADD_BUTTON,
    IDC_SEC_SKILLS_EDIT_BUTTON,
    IDC_SEC_SKILLS_REMOVE_BUTTON,
    IDC_SEC_SKILLS_REMOVE_ALL_BUTTON,
    [](Dialog& front, i32 number) {
        choose(front, IDC_TYPE_COMBO, number);
        const i32 mastery = number % 3;
        press(front, mastery == 0 ? IDC_BASIC_RADIO : mastery == 1 ? IDC_ADVANCED_RADIO : IDC_EXPERT_RADIO);
        return Entry{ chosen(front, IDC_TYPE_COMBO), mastery + eMasteryBasic };
    },
    [](Dialog& front) { return Entry{ chosen(front, IDC_TYPE_COMBO), front.radio(IDC_BASIC_RADIO) + eMasteryBasic }; },
};
const EntryList kArtifactList = {
    kArtifacts,
    IDC_ARTIFACT_LIST,
    IDC_ARTIFACTS_ADD_BUTTON,
    IDC_ARTIFACTS_EDIT_BUTTON,
    IDC_ARTIFACTS_REMOVE_BUTTON,
    IDC_ARTIFACTS_REMOVE_ALL_BUTTON,
    [](Dialog& front, i32 number) {
        choose(front, IDC_ARTIFACT_LIST, number);
        return Entry{ chosen(front, IDC_ARTIFACT_LIST), 0 };
    },
    [](Dialog& front) { return Entry{ chosen(front, IDC_ARTIFACT_LIST), 0 }; },
};
const EntryList kSpellList = {
    kSpells,
    IDC_SPELL_LIST,
    IDC_SPELLS_ADD_BUTTON,
    IDC_SPELLS_EDIT_BUTTON,
    IDC_SPELLS_REMOVE_BUTTON,
    IDC_SPELLS_REMOVE_ALL_BUTTON,
    [](Dialog& front, i32 number) {
        choose(front, IDC_SPELL_LIST, number);
        return Entry{ chosen(front, IDC_SPELL_LIST), 0 };
    },
    [](Dialog& front) { return Entry{ chosen(front, IDC_SPELL_LIST), 0 }; },
};
const EntryList kCreatureList = {
    kCreatures,
    IDC_CREATURES_LIST,
    IDC_CREATURES_ADD_BUTTON,
    IDC_CREATURES_EDIT_BUTTON,
    IDC_CREATURES_REMOVE_BUTTON,
    IDC_CREATURES_REMOVE_ALL_BUTTON,
    [](Dialog& front, i32 number) {
        choose(front, IDC_TYPE_COMBO, number);
        type(front, IDC_STACK_QUANTITY_EDIT, utf8::Text::number(100 * number + 1));
        return Entry{ chosen(front, IDC_TYPE_COMBO), 100 * number + 1 };
    },
    [](Dialog& front) {
        return Entry{ chosen(front, IDC_TYPE_COMBO), std::stoi(textOf(front, IDC_STACK_QUANTITY_EDIT)) };
    },
};

// Plays with a list and knows what must be in it.
class ListPlayer {
public:
    ListPlayer(Script& script, Dialog& panel, const EntryList& ids) : m_script(script), m_panel(panel), m_ids(ids) {}

    const std::vector<Entry>& entries() const { return m_entries; }
    i32 selected() const { return m_panel.get<List>(m_ids.list).selected(); }

    void add(i32 number)
    {
        const i32 at = selected();
        Entry entry = {};
        m_script.then([&](Dialog& front) {
            entry = m_ids.pick(front, number);
            press(front, IDOK);
        });
        press(m_panel, m_ids.addButton);
        m_entries.insert(at == -1 ? m_entries.end() : m_entries.begin() + at, entry);
        compare("after Add");
        check(selected() == (at == -1 ? -1 : at + 1), "the selected entry stays the same one");
    }

    // With the button, or with a double click.
    void change(i32 number, bool byDoubleClick)
    {
        const i32 at = selected();
        m_script.then([&](Dialog& front) {
            check(m_ids.shown(front) == m_entries[static_cast<size_t>(at)], "the entry is shown");
            m_entries[static_cast<size_t>(at)] = m_ids.pick(front, number);
            press(front, IDOK);
        });
        if (byDoubleClick)
            m_panel.get<List>(m_ids.list).doubleClick();
        else
            press(m_panel, m_ids.editButton);
        compare("after Edit");
        check(selected() == at, "the entry stays in its place");
    }

    // Opens a dialog and leaves it with Cancel.
    void cancel(i32 button)
    {
        m_script.then([&](Dialog& front) {
            m_ids.pick(front, 2);
            press(front, IDCANCEL);
        });
        press(m_panel, button);
        compare("after Cancel");
    }

    // With the button, or with the Delete key.
    void remove(bool byKey)
    {
        const i32 at = selected();
        if (byKey)
            m_panel.root().pressKey({ Key::Delete });
        else
            press(m_panel, m_ids.removeButton);
        m_entries.erase(m_entries.begin() + at);
        compare("after Remove");
        check(selected() == std::min(at, static_cast<i32>(m_entries.size()) - 1), "the next entry is selected");
    }

    void removeAll()
    {
        press(m_panel, m_ids.removeAllButton);
        m_entries.clear();
        compare("after Remove All");
    }

    void select(i32 index) { choose(m_panel, m_ids.list, index); }

    // Which of the buttons Add, Edit, Remove and Remove All can be pressed.
    void checkButtons(bool add, bool selectedOnes, bool removeAll)
    {
        check(isUsable(m_panel, m_ids.addButton) == add && isUsable(m_panel, m_ids.editButton) == selectedOnes
                  && isUsable(m_panel, m_ids.removeButton) == selectedOnes
                  && isUsable(m_panel, m_ids.removeAllButton) == removeAll,
              "the buttons of list " + std::to_string(m_ids.list));
    }

private:
    void compare(const std::string& when)
    {
        const auto& list = m_panel.get<List>(m_ids.list);
        bool same = list.count() == static_cast<i32>(m_entries.size());
        for (size_t index = 0; same && index < m_entries.size(); ++index)
            same = list.itemData(static_cast<i32>(index)) == (m_entries[index].type | m_entries[index].amount << 16);
        check(same, "list " + std::to_string(m_ids.list) + " " + when);
    }

    Script& m_script;
    Dialog& m_panel;
    const EntryList& m_ids;
    std::vector<Entry> m_entries;
};

// Everything that a list on the contents page can do. Leaves four entries.
std::vector<Entry> playList(Script& script, Page& page, const EntryList& ids)
{
    ListPlayer player(script, turnToCategory(page, ids.category), ids);
    player.checkButtons(true, false, false);
    player.cancel(ids.addButton);
    player.add(5);
    player.add(7);
    player.checkButtons(true, false, true);
    player.select(1);
    player.checkButtons(true, true, true);
    player.add(9);
    player.cancel(ids.editButton);
    player.change(11, false);
    player.change(13, true);
    player.select(0);
    player.change(3, false);
    player.add(4);
    player.select(3);
    player.remove(true);
    player.remove(false);
    check(player.entries().size() == 2 && player.selected() == 1, "two entries are left");
    player.removeAll();
    player.checkButtons(true, false, false);
    for (const i32 number : { 1, 6, 0, 8 })
        player.add(number);
    return player.entries();
}

void contentsLists(Script& script)
{
    Subject event(script, "an event without contents", emptyEvent(GAME_VERSION_SOD));
    std::vector<Entry> skills;
    std::vector<Entry> artifacts;
    std::vector<Entry> spells;
    std::vector<Entry> creatures;
    event.change([&](Dialog& front) {
        Page& page = turnTo(front, kContents);
        skills = playList(script, page, kSkillList);
        artifacts = playList(script, page, kArtifactList);
        spells = playList(script, page, kSpellList);
        creatures = playList(script, page, kCreatureList);
    });
    const TBlackBox::TContents& contents = event.object<TEvent>().getContents();
    check(contents.getSecondarySkills().size() == 4 && contents.getArtifacts().size() == 4 && contents.getSpells().size() == 4
              && contents.getCreatureStacks().size() == 4,
          "four entries in each list");
    for (size_t index = 0; index < 4; ++index) {
        const TSecondarySkillRecord& skill = contents.getSecondarySkills()[index];
        check(skill.getType() == skills[index].type && skill.getMastery() == skills[index].amount, "the event's skill");
        check(contents.getArtifacts()[index] == artifacts[index].type, "the event's artifact");
        check(contents.getSpells()[index] == spells[index].type, "the event's spell");
        const TCreatureStack& stack = contents.getCreatureStacks()[index];
        check(stack.getCreatureType() == creatures[index].type && i32(stack.getQuantity()) == creatures[index].amount,
              "the event's creatures");
    }
    // Remove All needs no selected entry.
    event.change([&](Dialog& front) {
        ListPlayer player(script, turnToCategory(turnTo(front, kContents), kArtifacts), kArtifactList);
        player.checkButtons(true, false, true);
        press(turnToCategory(turnTo(front, kContents), kArtifacts), IDC_ARTIFACTS_REMOVE_ALL_BUTTON);
        player.checkButtons(true, false, false);
    });
    check(event.object<TEvent>().getContents().getArtifacts().empty(), "no artifact is left");
}

// How much goes into the lists, and what is offered twice.
void contentsLimits(Script& script)
{
    Subject event(script, "an event without contents", emptyEvent(GAME_VERSION_SOD));
    size_t numSpells = 0;
    event.change([&](Dialog& front) {
        Page& page = turnTo(front, kContents);
        const auto fill = [&](const EntryList& ids) {
            Dialog& panel = turnToCategory(page, ids.category);
            ListPlayer player(script, panel, ids);
            while (isUsable(panel, ids.addButton))
                player.add(0);
            player.select(2);
            player.remove(true);
            check(isUsable(panel, ids.addButton), "there is room again");
            player.select(0);
            player.add(0);
            check(!isUsable(panel, ids.addButton), "and none after one more");
            for (size_t left = 0; left < player.entries().size(); ++left)
                for (size_t right = 0; right < left; ++right)
                    if (ids.category == kSecondarySkills || ids.category == kSpells)
                        check(player.entries()[left].type != player.entries()[right].type, "an entry is there once");
            return player.entries().size();
        };
        check(fill(kSkillList) == TBlackBox::TContents::s_kMaxSecSkills, "eight skills");
        check(fill(kArtifactList) == TBlackBox::TContents::s_kMaxArtifacts, "64 artifacts");
        check(fill(kCreatureList) == TBlackBox::TContents::s_kMaxCreatureStacks, "seven stacks");
        numSpells = fill(kSpellList);
    });
    size_t offered = 0;
    for (u32 spell = 0; spell < kNumSpells; ++spell)
        offered += !(akSpellTraits[spell].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT)
                   && akSpellTraits[spell].m_school != const_invalid_school;
    check(numSpells == offered && event.object<TEvent>().getContents().getSpells().size() == offered, "every spell");
}

// What the pickers of the contents page offer in each version.
void versions(Script& script)
{
    const struct {
        EGameVersion version;
        i32 numArtifacts;
        i32 numCreatures;
    } versions[] = {
        { GAME_VERSION_ROE, kNumRoEArtifacts, eCreaturePixie },
        { GAME_VERSION_AB, kNumABArtifacts, kNumCreatureTypes },
        { GAME_VERSION_SOD, kNumArtifacts, kNumCreatureTypes },
    };
    for (const auto& version : versions) {
        const auto checkOffer = [&](Dialog& front, i32 id, i32 count, const std::string& what) {
            const auto& items = front.get<ItemControl>(id);
            i32 highest = 0;
            for (i32 index = 0; index < items.count(); ++index)
                highest = std::max(highest, i32(items.itemData(index)));
            check(highest < count && highest >= count - 6, what + " of version " + std::to_string(version.version));
        };
        Subject event(script, "an event without contents", emptyEvent(version.version));
        event.keep([&](Dialog& front) {
            Page& page = turnTo(front, kContents);
            script.then([&](Dialog& picker) {
                check(!isUsable(picker, IDOK), "an artifact must be chosen");
                checkOffer(picker, IDC_ARTIFACT_LIST, version.numArtifacts, "the artifacts");
                press(picker, IDCANCEL);
            });
            press(turnToCategory(page, kArtifacts), IDC_ARTIFACTS_ADD_BUTTON);
            script.then([&](Dialog& picker) {
                checkOffer(picker, IDC_TYPE_COMBO, version.numCreatures, "the creatures");
                press(picker, IDCANCEL);
            });
            press(turnToCategory(page, kCreatures), IDC_CREATURES_ADD_BUTTON);
        });
        Subject monster(script, "a monster", plain<TMonster>(version.version));
        monster.keep([&](Dialog& front) {
            checkOffer(turnTo(front, kTreasure), IDC_ARTIFACT_COMBO, version.numArtifacts, "a monster's artifacts");
        });
    }
}

// A click in a picker's list lets OK through, and a double click is one.
void pickers(Script& script)
{
    Subject event(script, "an event without contents", emptyEvent(GAME_VERSION_SOD));
    event.change([&](Dialog& front) {
        Page& page = turnTo(front, kContents);
        for (const EntryList* ids : { &kArtifactList, &kSpellList }) {
            script.then([ids](Dialog& picker) {
                check(!isUsable(picker, IDOK), "something must be chosen");
                choose(picker, ids->list, 6);
                check(isUsable(picker, IDOK), "then OK can be pressed");
                picker.get<List>(ids->list).doubleClick();
            });
            press(turnToCategory(page, ids->category), ids->addButton);
        }
        script.then([](Dialog& picker) {
            type(picker, IDC_STACK_QUANTITY_EDIT, "0");
            leave(picker);
            check(textOf(picker, IDC_STACK_QUANTITY_EDIT) == "1", "a stack has at least one creature");
            step(picker, IDC_STACK_QUANTITY_SPIN, 1);
            press(picker, IDOK);
        });
        press(turnToCategory(page, kCreatures), IDC_CREATURES_ADD_BUTTON);
    });
    const TBlackBox::TContents& contents = event.object<TEvent>().getContents();
    check(contents.getArtifacts().size() == 1 && contents.getSpells().size() == 1, "one artifact and one spell");
    check(contents.getCreatureStacks().size() == 1 && contents.getCreatureStacks()[0].getQuantity() == 2, "one stack");
}

// --- Monsters --------------------------------------------------------------------------

void monsterGeneral(Script& script)
{
    Subject monster(script, "a monster", plain<TMonster>(GAME_VERSION_SOD));
    monster.change([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        check(!textOf(page, IDC_CREATURE_TYPE_STATIC).empty(), "the monster has a name");
        check(isChecked(page, IDC_RANDOM_QTY_RADIO) && !isUsable(page, IDC_QUANTITY_EDIT)
                  && textOf(page, IDC_QUANTITY_EDIT).empty(),
              "their number is random");
        check(isChecked(page, IDC_AGGRESSIVE_RADIO), "they are aggressive");
        press(page, IDC_CUSTOM_QTY_RADIO);
        check(isUsable(page, IDC_QUANTITY_SPIN) && textOf(page, IDC_QUANTITY_EDIT) == "1", "it starts at 1");
        type(page, IDC_QUANTITY_EDIT, "9999");
        leave(page);
        check(textOf(page, IDC_QUANTITY_EDIT) == std::to_string(TMonster::s_kMaxQuantity), "and has an end");
        step(page, IDC_QUANTITY_SPIN, -1);
        press(page, IDC_SAVAGE_RADIO);
        press(page, IDC_NEVER_FLEES_CHECK);
        press(page, IDC_NEVER_GROWS_CHECK);
        type(page, IDC_MESSAGE_EDIT, "Grr.");
    });
    const TMonster& object = monster.object<TMonster>();
    check(object.getQuantity() == TMonster::s_kMaxQuantity - 1 && object.getDisposition() == TMonster::eDispositionSavage
              && object.getBNeverFlees() && object.getBNeverGrows() && object.getMessage() == "Grr.",
          "the monster as it was entered");
    monster.change([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        press(page, IDC_RANDOM_QTY_RADIO);
        check(textOf(page, IDC_QUANTITY_EDIT).empty() && !isUsable(page, IDC_QUANTITY_EDIT), "any number again");
        press(page, IDC_COMPLIANT_RADIO);
    });
    check(monster.object<TMonster>().getQuantity() == 0
              && monster.object<TMonster>().getDisposition() == TMonster::eDispositionCompliant,
          "any number of compliant monsters");

    // The map of another program can have such a number.
    monster.model<TMonster>().setQuantity(u32(-5));
    monster.confirm([](Dialog& front) {
        check(textOf(turnTo(front, kGeneral), IDC_QUANTITY_EDIT) == "-5", "a number below 0 has its sign");
        press(front, IDCANCEL);
    });

    Subject old(script, "a monster of the first game", plain<TMonster>(GAME_VERSION_ROE));
    old.keep([](Dialog& front) {
        check(cannotType(turnTo(front, kGeneral), IDC_MESSAGE_EDIT, std::string(TMonster::s_kMaxMessageLen + 1, 'x')),
              "messages of the first game have a limit");
    });
}

// Retail bug: a quantity of 0 undoes what else was changed on the page. A build
// with the fixes keeps it.
void quantityZero(Script& script)
{
    Subject monster(script, "monsters of a known number", anyWith<TMonster>([](const TGameMap&, const TMonster& object) {
        return object.getQuantity() > 0 && object.getMessage().empty()
            && object.getDisposition() == TMonster::eDispositionAggressive && !object.getBNeverFlees();
    }));
    const auto change = [](Page& page) {
        type(page, IDC_MESSAGE_EDIT, "Boo!");
        press(page, IDC_FRIENDLY_RADIO);
        press(page, IDC_NEVER_FLEES_CHECK);
    };
    const std::string kept = kFixesBugs ? "Boo!" : "";
    monster.change([&change, &kept](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        change(page);
        type(page, IDC_QUANTITY_EDIT, "0");
        leave(page);
        check(isChecked(page, IDC_RANDOM_QTY_RADIO) && !isUsable(page, IDC_QUANTITY_EDIT), "0 is any number");
        check(textOf(page, IDC_MESSAGE_EDIT) == kept
                  && isChecked(page, kFixesBugs ? IDC_FRIENDLY_RADIO : IDC_AGGRESSIVE_RADIO)
                  && isChecked(page, IDC_NEVER_FLEES_CHECK) == kFixesBugs,
              "the other changes");
    });
    check(monster.object<TMonster>().getQuantity() == 0 && monster.object<TMonster>().getMessage().bytes() == kept,
          "the number and the message");
    monster.change([&change](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        change(page);
        press(page, IDC_CUSTOM_QTY_RADIO);
        type(page, IDC_QUANTITY_EDIT, "");
        leave(page);
        check(textOf(page, IDC_MESSAGE_EDIT) == "Boo!" && isChecked(page, IDC_FRIENDLY_RADIO), "but not those of before");
    });
    check(monster.object<TMonster>().getMessage() == "Boo!", "the monster's message");
    // The Enter key takes the page's values first, so they are kept.
    monster.confirm([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        press(page, IDC_CUSTOM_QTY_RADIO);
        type(page, IDC_MESSAGE_EDIT, "Hello.");
        type(page, IDC_QUANTITY_EDIT, "0");
        front.root().pressKey({ Key::Enter });
    });
    check(monster.object<TMonster>().getMessage() == "Hello." && monster.object<TMonster>().getQuantity() == 0,
          "the message stays with the Enter key");
    // So does a click on another tab.
    monster.change([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        type(page, IDC_MESSAGE_EDIT, "Grr.");
        press(page, IDC_CUSTOM_QTY_RADIO);
        type(page, IDC_MESSAGE_EDIT, "Boo!!");
        type(page, IDC_QUANTITY_EDIT, "0");
        Dialog& sheet = front.root();
        static_cast<TabStrip*>(sheet.children().back())->choose(1);
        check(sheet.focused() == sheet.children().back(), "the tab takes the focus from the page that went");
    });
    check(monster.object<TMonster>().getMessage() == "Boo!!" && monster.object<TMonster>().getQuantity() == 0,
          "the message stays with the other page in front");

    Subject resource(script, "a known amount of a resource",
                     anyWith<TGameResource>([](const TGameMap&, const TGameResource& object) {
                         return object.getQuantity() > 0 && object.getMessage().empty();
                     }));
    resource.change([&kept](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        type(page, IDC_MESSAGE_EDIT, "Boo!");
        type(page, IDC_QUANTITY_EDIT, "0");
        leave(page);
        check(isChecked(page, IDC_RANDOM_QTY_RADIO) && textOf(page, IDC_MESSAGE_EDIT) == kept, "the resource's message");
    });
    check(resource.object<TGameResource>().getQuantity() == 0, "any amount of the resource");
}

void monsterTreasure(Script& script)
{
    Subject monster(script, "a monster", plain<TMonster>(GAME_VERSION_SOD));
    intptr_t artifact = 0;
    monster.change([&artifact](Dialog& front) {
        Page& page = turnTo(front, kTreasure);
        check(page.get<Combo>(IDC_ARTIFACT_COMBO).text() == kSelNoneStr, "the monster has no artifact");
        const i32 edits[] = { IDC_RESOURCE1_EDIT, IDC_RESOURCE2_EDIT, IDC_RESOURCE3_EDIT, IDC_RESOURCE4_EDIT,
                              IDC_RESOURCE5_EDIT, IDC_RESOURCE6_EDIT, IDC_RESOURCE7_EDIT };
        i32 quantity = 0;
        for (const i32 id : edits)
            type(page, id, utf8::Text::number(++quantity));
        check(cannotType(page, IDC_RESOURCE1_EDIT, "100000"), "five digits");
        step(page, IDC_RESOURCE7_SPIN, 1);
        choose(page, IDC_ARTIFACT_COMBO, 30);
        artifact = chosen(page, IDC_ARTIFACT_COMBO);
    });
    const TMonster& object = monster.object<TMonster>();
    for (i32 type = 0; type < kNumGameResourceTypes; ++type)
        check(i32(object.getResourceQuantity(TGameResourceType(type))) == (type == eResourceGold ? 8 : type + 1),
              "the monster's resource " + std::to_string(type));
    check(object.getArtifact() == artifact, "the monster's artifact");
    monster.change([](Dialog& front) {
        Page& page = turnTo(front, kTreasure);
        type(page, IDC_RESOURCE2_EDIT, "");
        const auto& artifacts = page.get<Combo>(IDC_ARTIFACT_COMBO);
        choose(page, IDC_ARTIFACT_COMBO, artifacts.itemWith(eArtifactNone));
    });
    check(monster.object<TMonster>().getResourceQuantity(eResourceMercury) == 0
              && monster.object<TMonster>().getArtifact() == eArtifactNone,
          "no mercury and no artifact");
}

// --- Artifacts, spell scrolls and resources ----------------------------------------------

void spellScroll(Script& script)
{
    Subject scroll(script, "a spell scroll", anyWith<TSpellScroll>([](const TGameMap&, const TSpellScroll&) { return true; }));
    intptr_t spell = 0;
    scroll.change([&](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        check(chosen(page, IDC_SCROLL_SPELL_COMBO) == scroll.object<TSpellScroll>().getSpell(), "the scroll's spell");
        choose(page, IDC_SCROLL_SPELL_COMBO, page.get<Combo>(IDC_SCROLL_SPELL_COMBO).selected() == 14 ? 15 : 14);
        spell = chosen(page, IDC_SCROLL_SPELL_COMBO);
        type(page, IDC_MESSAGE_EDIT, "Read me");
    });
    check(scroll.object<TSpellScroll>().getSpell() == spell && scroll.object<TSpellScroll>().getMessage() == "Read me",
          "the scroll as it was entered");
}

void resource(Script& script)
{
    Subject resource(script, "a resource", plain<TGameResource>(GAME_VERSION_SOD));
    resource.change([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        check(isChecked(page, IDC_RANDOM_QTY_RADIO) && !isUsable(page, IDC_QUANTITY_SPIN), "any amount");
        press(page, IDC_CUSTOM_QTY_RADIO);
        check(textOf(page, IDC_QUANTITY_EDIT) == "1", "it starts at 1");
        check(cannotType(page, IDC_QUANTITY_EDIT, "100000"), "five digits");
        type(page, IDC_QUANTITY_EDIT, "99998");
        type(page, IDC_MESSAGE_EDIT, "Shiny");
    });
    const TGameResource& object = resource.object<TGameResource>();
    check(object.getQuantity() == 99998 && object.getMessage() == "Shiny", "the resource as it was entered");
    resource.change([](Dialog& front) { press(turnTo(front, kGeneral), IDC_RANDOM_QTY_RADIO); });
    check(resource.object<TGameResource>().getQuantity() == 0, "any amount again");
}

// --- What only other programs put into a map ------------------------------------------------

// A value that a list does not offer: nothing is selected, and OK keeps it.
void unlisted(Script& script)
{
    Subject monster(script, "a monster with a spell book", plain<TMonster>(GAME_VERSION_SOD));
    monster.model<TMonster>().setArtifact(eArtifactSpellbook);
    monster.keep([](Dialog& front) {
        check(turnTo(front, kTreasure).get<Combo>(IDC_ARTIFACT_COMBO).selected() == -1, "the spell book is not offered");
    });

    SpellID hidden = SpellID(0);
    while (!(akSpellTraits[hidden].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT))
        hidden = SpellID(hidden + 1);
    Subject scroll(script, "a scroll with a hidden spell",
                   anyWith<TSpellScroll>([](const TGameMap&, const TSpellScroll&) { return true; }));
    scroll.model<TSpellScroll>().setSpell(hidden);
    scroll.keep([](Dialog& front) {
        check(turnTo(front, kGeneral).get<Combo>(IDC_SCROLL_SPELL_COMBO).selected() == -1, "the spell is not offered");
    });

    Subject artifact(script, "an artifact with ballistas", plain<TGameArtifact>(GAME_VERSION_SOD));
    TArmy army;
    army[2] = TCreatureStack(eCreatureBallista, 3);
    artifact.model<TGameArtifact>().setBCustomGuardians(true);
    artifact.model<TGameArtifact>().setGuardians(army);
    artifact.keep([](Dialog& front) {
        Page& page = turnTo(front, kGuardians);
        check(page.get<Dialog>(IDD_ARMY).get<Combo>(IDC_TYPE_COMBO3).selected() == -1, "a ballista is not offered");
        press(page, IDC_CUSTOMIZE_CHECK);
        press(page, IDC_CUSTOMIZE_CHECK);
    });

    Subject event(script, "an event with odd contents", emptyEvent(GAME_VERSION_SOD));
    TBlackBox::TContents& contents = *event.model<TEvent>().getPContents();
    contents.setMoraleBonus(5);
    contents.setLuckBonus(-9);
    contents.setArtifacts({ eArtifactSpellScroll });
    contents.setSpells({ hidden });
    contents.setCreatureStacks({ TCreatureStack(eCreatureBallista, 3) });
    event.keep([&](Dialog& front) {
        Page& page = turnTo(front, kContents);
        for (const EntryList* ids : { &kArtifactList, &kSpellList }) {
            script.then([ids](Dialog& picker) {
                check(picker.get<List>(ids->list).selected() == -1 && !isUsable(picker, IDOK), "nothing is selected");
                press(picker, IDCANCEL);
            });
            Dialog& panel = turnToCategory(page, ids->category);
            choose(panel, ids->list, 0);
            press(panel, ids->editButton);
        }
        script.then([](Dialog& picker) {
            check(picker.get<Combo>(IDC_TYPE_COMBO).selected() == -1, "no creature is selected");
            press(picker, IDOK);
        });
        Dialog& panel = turnToCategory(page, kCreatures);
        choose(panel, IDC_CREATURES_LIST, 0);
        press(panel, IDC_CREATURES_EDIT_BUTTON);
    });
}

}

void edits()
{
    Script script;
    Desktop desktop(script, kMapEditorResources);
    const struct {
        const char* name;
        void (*play)(Script& script);
    } parts[] = {
        { "messages", message },
        { "guardians", guardians },
        { "event: players", eventGeneral },
        { "contents: bonuses", bonuses },
        { "contents: lists", contentsLists },
        { "contents: limits", contentsLimits },
        { "contents: pickers", pickers },
        { "monster", monsterGeneral },
        { "monster: treasure", monsterTreasure },
        { "a quantity of 0", quantityZero },
        { "spell scroll", spellScroll },
        { "resource", resource },
        { "versions", versions },
        { "values that no list has", unlisted },
    };
    for (const auto& part : parts) {
        std::printf("%s\n", part.name);
        part.play(script);
    }
}

}
