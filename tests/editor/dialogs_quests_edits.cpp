// Every kind of field of the dialogs of seer's huts and quest guards, changed
// by a scripted player on a small map of its own: with Cancel the map stays
// what it was, with OK it has what the player entered.
#include "dialogs_quests.h"

#include <cstdio>
#include <initializer_list>
#include <set>

#include "adventureobjecttype.h"
#include "artifact.h"
#include "questtype.h"
#include "retailobjecttype.h"
#include "Editor/EditQuestDlg.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/Monster.h"
#include "Editor/ObjectTypeTable.h"
#include "Editor/QuestGuard.h"
#include "Editor/Resources.h"
#include "Editor/Town.h"
#include "Editor/resource.h"

using namespace dialogs;
using map_test::checkSame;
using map_test::unpackedBytes;

namespace quests_test {
namespace {

i32 g_checked = 0;

void check(bool condition, const std::string& text)
{
    ++g_checked;
    map_test::check(condition, text);
}

void checkEqual(const std::string& actual, const std::string& expected, const std::string& text)
{
    check(actual == expected, text + ": \"" + actual + "\", not \"" + expected + "\"");
}

// --- The map ----------------------------------------------------------------

struct Client : TGameMap::TClient {
    void onMapObjectRemoved(bool, TMapLayerObjectID) override {}
};
Client g_client;

const TObjectType& paletteType(i32 type)
{
    for (const TObjectType& candidate : kObjectTypeTable.m_objectTypes)
        if (candidate.getType() == type)
            return candidate;
    throw std::logic_error("no object " + std::to_string(type) + " in the palette");
}

// A map of grass with a seer's hut, a quest guard, and heroes and monsters to
// defeat.
class Site {
public:
    explicit Site(EGameVersion version) : map(&g_client, version, TGameMap::TSize(0), false)
    {
        for (u32 y = 0; y < map.getHeight(); ++y)
            for (u32 x = 0; x < map.getWidth(); ++x)
                map.getPLayer(false)->getPCell(x, y)->setTerrainType(eTerrainGrass);
        hut = place(paletteType(SEER), ePlayerNone);
        knight = place(THero::s_akClassTraits[eClassKnight].m_objType, TPlayer(0));
        const TMapObjectRef town = place(paletteType(TOWN), TPlayer(1));
        const std::auto_ptr<TGameObject> visitor =
            map.createObject(THero::s_akClassTraits[eClassWizard].m_objType, TPlayer(1));
        map.setVisitingHero(dynamic_cast<const THero*>(visitor.get()), town.getBSecondLayer(), town.getObjectID());
        place(THero::s_akClassTraits[kNumHeroClasses].m_objType, TPlayer(2));
        place(paletteType(MONSTER), ePlayerNone);
        place(paletteType(RANDOM_MONSTER), ePlayerNone);
        // The first game has none.
        if (version >= GAME_VERSION_AB)
            guard = place(paletteType(QUEST_GUARD), ePlayerNone);
    }

    // The step first with Cancel and then with OK.
    void change(const TMapObjectRef& ref, const std::string& name, const std::function<void(Dialog&, Script&)>& step)
    {
        const std::string before = unpackedBytes(map);
        for (const i32 button : { IDCANCEL, IDOK }) {
            const bool changed = play(ref, [&](Dialog& front, Script& script) {
                step(front, script);
                press(front, button);
            });
            check(changed == (button == IDOK), name + ": whether the dialog changed something");
            if (button == IDCANCEL)
                checkSame(before, unpackedBytes(map), name + " with Cancel");
        }
        check(unpackedBytes(map) != before, name + " is in the file");
    }

    // The step closes the dialog.
    bool play(const TMapObjectRef& ref, const std::function<void(Dialog&, Script&)>& step)
    {
        Script script;
        Desktop desktop(script, kMapEditorResources);
        return edit(map, ref, script, [&](Dialog& front) { step(front, script); });
    }

    // Opens the dialog, looks and closes it.
    void look(const TMapObjectRef& ref, const std::function<void(Dialog&, Script&)>& step)
    {
        play(ref, [&step](Dialog& front, Script& script) {
            step(front, script);
            press(front, IDCANCEL);
        });
    }

    // An object as another program could have written it.
    template <class Object>
    Object& object(const TMapObjectRef& ref)
    {
        return dynamic_cast<Object&>(*map.getPLayer(ref.getBSecondLayer())->getPObject(ref.getObjectID()));
    }

    TGameMap map;
    TMapObjectRef hut;
    TMapObjectRef knight;
    TMapObjectRef guard;

private:
    TMapObjectRef place(const TObjectType& type, TPlayer owner)
    {
        std::auto_ptr<TGameObject> object = map.createObject(type, owner);
        TTileExtent changed;
        for (u32 y = 0; y < map.getHeight(); ++y)
            for (u32 x = 0; x < map.getWidth(); ++x)
                if (map.isValidPlacement(*object, false, x, y))
                    return TMapObjectRef(false, map.placeObject(false, object, TTilePoint(x, y), &changed));
        throw std::logic_error("no place for the object");
    }
};

// --- The player -------------------------------------------------------------

std::string textOf(const Dialog& dialog, i32 id) { return dialog.control(id).text().bytes(); }
bool isUsable(const Dialog& dialog, i32 id) { return dialog.control(id).isUsable(); }
bool isChecked(const Dialog& dialog, i32 id) { return dialog.get<Button>(id).check() != 0; }

bool contains(const std::string& text, const std::string& part)
{
    return text.find(part) != std::string::npos;
}

void chooseWith(Dialog& dialog, i32 id, intptr_t data)
{
    const i32 index = dialog.get<ItemControl>(id).itemWith(data);
    if (index == -1)
        throw std::logic_error("control " + std::to_string(id) + " has no item for " + std::to_string(data));
    choose(dialog, id, index);
}

intptr_t chosen(const Dialog& dialog, i32 id)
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

// Opens a dialog with a button, plays the step in it and closes it.
void open(Script& script, Dialog& from, i32 button, const Step& step, i32 answer = IDOK)
{
    script.then([&step, answer](Dialog& front) {
        step(front);
        press(front, answer);
    });
    press(from, button);
}

// One kind of quest or reward: its radio button, what the player does on its
// page, and what that makes.
template <class Thing>
struct Case {
    std::string name;
    i32 radio;
    std::function<void(Dialog& front, Script& script)> step;
    std::function<Thing*()> expected;
    // In the description afterwards.
    std::function<std::string()> words;
};

// --- Quests -------------------------------------------------------------------

using QuestCase = Case<TQuest>;

void experienceLevel(Dialog& front, Script&)
{
    Dialog& page = panel(front, IDD_QUEST_EXPERIENCE_LEVEL);
    check(isUsable(front, IDOK), "level 1 is offered");
    type(page, IDC_EXPERIENCE_LEVEL_EDIT, "0");
    check(!isUsable(front, IDOK), "level 0 holds OK off");
    leave(page);
    check(isUsable(front, IDOK) && textOf(page, IDC_EXPERIENCE_LEVEL_EDIT) == "1", "leaving the level makes it 1");
    type(page, IDC_EXPERIENCE_LEVEL_EDIT, "");
    check(!isUsable(front, IDOK), "so does no level");
    check(cannotType(page, IDC_EXPERIENCE_LEVEL_EDIT, "100"), "a level has two digits");
    type(page, IDC_EXPERIENCE_LEVEL_EDIT, "99");
    step(page, IDC_EXPERIENCE_LEVEL_SPIN, 1);
    step(page, IDC_EXPERIENCE_LEVEL_SPIN, -2);
}

void primarySkills(Dialog& front, Script&)
{
    Dialog& page = panel(front, IDD_QUEST_PRIMARY_SKILL_LEVEL);
    check(!isUsable(front, IDOK), "no skill holds OK off");
    type(page, IDC_ATTACK_EDIT, "7");
    check(isUsable(front, IDOK), "one skill is enough");
    type(page, IDC_KNOWLEDGE_EDIT, "99");
    type(page, IDC_ATTACK_EDIT, "0");
    check(isUsable(front, IDOK), "another one, too");
    type(page, IDC_KNOWLEDGE_EDIT, "");
    check(!isUsable(front, IDOK), "nothing typed is no skill");
    step(page, IDC_DEFENSE_SPIN, 3);
    type(page, IDC_SPELL_POWER_EDIT, "12");
}

void bringResources(Dialog& front, Script&)
{
    Dialog& page = panel(front, IDD_QUEST_BRING_RESOURCES);
    check(!isUsable(front, IDOK), "no resource holds OK off");
    const struct {
        i32 edit;
        const char* text;
    } typed[] = { { IDC_RESOURCE1_EDIT, "1" },   { IDC_RESOURCE2_EDIT, "22" }, { IDC_RESOURCE3_EDIT, "333" },
                  { IDC_RESOURCE4_EDIT, "4444" }, { IDC_RESOURCE5_EDIT, "5" },  { IDC_RESOURCE6_EDIT, "66" } };
    for (const auto& resource : typed) {
        type(page, resource.edit, utf8::View::parse(resource.text));
        check(isUsable(front, IDOK), "one resource is enough");
    }
    type(page, IDC_RESOURCE1_EDIT, "");
    type(page, IDC_RESOURCE7_EDIT, "99999");
    check(cannotType(page, IDC_RESOURCE7_EDIT, "100000"), "a resource has five digits");
}

// Fills the list, then changes and removes artifacts in every way there is.
void bringArtifacts(Dialog& front, Script& script, std::multiset<TArtifact>& artifacts)
{
    Dialog& page = panel(front, IDD_QUEST_BRING_ARTIFACTS);
    List& list = page.get<List>(IDC_ARTIFACT_LIST);
    const auto pick = [&](i32 button, i32 index, i32 answer = IDOK) {
        open(script, page, button, [index](Dialog& picker) { choose(picker, IDC_ARTIFACT_LIST, index); }, answer);
    };
    for (i32 count = list.count(); count > 0; --count) {
        choose(page, IDC_ARTIFACT_LIST, 0);
        press(page, IDC_QUEST_REMOVE_BUTTON);
    }
    check(!isUsable(front, IDOK) && !isUsable(page, IDC_QUEST_REMOVE_ALL_BUTTON), "no artifact holds OK off");
    pick(IDC_QUEST_ADD_BUTTON, 3, IDCANCEL);
    check(list.count() == 0, "Cancel adds no artifact");
    for (i32 index = 0; index < 8; ++index) {
        check(isUsable(page, IDC_QUEST_ADD_BUTTON), "eight artifacts have room");
        // One artifact twice.
        pick(IDC_QUEST_ADD_BUTTON, index == 1 ? 0 : index);
    }
    check(!isUsable(page, IDC_QUEST_ADD_BUTTON) && isUsable(front, IDOK), "a ninth has none");
    check(!isUsable(page, IDC_QUEST_EDIT_BUTTON) && !isUsable(page, IDC_QUEST_REMOVE_BUTTON), "none is chosen");
    press(page, IDC_QUEST_REMOVE_ALL_BUTTON);
    check(list.count() == 0 && !isUsable(front, IDOK), "all are removed");
    for (i32 index = 0; index < 5; ++index)
        pick(IDC_QUEST_ADD_BUTTON, index);
    const std::string second = list.itemText(1).bytes();
    choose(page, IDC_ARTIFACT_LIST, 1);
    pick(IDC_QUEST_EDIT_BUTTON, 10, IDCANCEL);
    checkEqual(list.itemText(1).bytes(), second, "Cancel keeps the artifact");
    pick(IDC_QUEST_EDIT_BUTTON, 10);
    check(list.itemText(1).bytes() != second && list.selected() == 1, "another artifact in its place");
    script.then([](Dialog& picker) {
        choose(picker, IDC_ARTIFACT_LIST, 11);
        press(picker, IDOK);
    });
    list.doubleClick();
    choose(page, IDC_ARTIFACT_LIST, 4);
    front.pressKey({ Key::Delete });
    check(list.count() == 4 && list.selected() == 3, "the Delete key removes the last, and the one before is chosen");
    press(page, IDC_QUEST_REMOVE_BUTTON);
    artifacts.clear();
    for (i32 index = 0; index < list.count(); ++index)
        artifacts.insert(TArtifact(list.itemData(index)));
    check(artifacts.size() == 3, "three artifacts are left");
}

void bringCreatures(Dialog& front, Script& script)
{
    Dialog& page = panel(front, IDD_QUEST_BRING_CREATURES);
    List& list = page.get<List>(IDC_QUEST_CREATURE_LIST);
    const auto stack = [&](i32 button, TCreatureType creature, const char* quantity, i32 answer = IDOK) {
        const Step enter = [&](Dialog& editor) {
            chooseWith(editor, IDC_TYPE_COMBO, creature);
            type(editor, IDC_STACK_QUANTITY_EDIT, utf8::View::parse(quantity));
        };
        open(script, page, button, enter, answer);
    };
    check(!isUsable(front, IDOK), "no creature holds OK off");
    stack(IDC_QUEST_ADD_BUTTON, eCreaturePikeman, "10", IDCANCEL);
    check(list.count() == 0, "Cancel adds no creature");
    for (const TCreatureType creature : { eCreaturePikeman, eCreatureGriffin, eCreatureLightCrossbowman })
        stack(IDC_QUEST_ADD_BUTTON, creature, "10");
    const Step offered = [](Dialog& editor) {
        check(editor.get<Combo>(IDC_TYPE_COMBO).itemWith(eCreatureGriffin) == -1, "a creature can be there once");
    };
    open(script, page, IDC_QUEST_ADD_BUTTON, offered, IDCANCEL);
    choose(page, IDC_QUEST_CREATURE_LIST, 1);
    stack(IDC_QUEST_EDIT_BUTTON, eCreatureAngel, "9999");
    choose(page, IDC_QUEST_CREATURE_LIST, 2);
    front.pressKey({ Key::Delete });
    stack(IDC_QUEST_ADD_BUTTON, eCreatureGriffin, "0");
    check(list.count() == 3 && list.itemText(1).bytes() == std::string(akCreatureTypeTraits[eCreatureAngel].m_name.bytes()) + "\t9999",
          "the creatures and their numbers are listed");
    for (const TCreatureType creature :
         { eCreatureLightCrossbowman, eCreatureSwordsman, eCreatureMonk, eCreatureCavalier }) {
        check(isUsable(page, IDC_QUEST_ADD_BUTTON), "seven creatures have room");
        stack(IDC_QUEST_ADD_BUTTON, creature, "1");
    }
    check(!isUsable(page, IDC_QUEST_ADD_BUTTON), "an eighth has none");
    for (i32 index = 6; index >= 3; --index) {
        choose(page, IDC_QUEST_CREATURE_LIST, index);
        press(page, IDC_QUEST_REMOVE_BUTTON);
    }
}

// Every kind of quest with a deadline, on the hut and on the guard, one after
// the other.
void quests(Site& site)
{
    u32 link = 0;
    i32 hero = eHeroNone;
    std::multiset<TArtifact> artifacts;
    std::string target;
    const auto chooseTarget = [&](Dialog& page, i32 combo, i32 index) {
        choose(page, combo, index);
        link = static_cast<u32>(chosen(page, combo));
        target = page.control(combo).text().bytes();
    };
    const auto defeatHero = [&](i32 index) {
        return [&, index](Dialog& front, Script&) {
            Dialog& page = panel(front, IDD_QUEST_DEFEAT_HERO);
            check(page.get<Combo>(IDC_HERO_COMBO).count() == 3, "the heroes on the map and in the towns are offered");
            chooseTarget(page, IDC_HERO_COMBO, index);
        };
    };
    const auto defeatMonster = [&](i32 index) {
        return [&, index](Dialog& front, Script&) {
            Dialog& page = panel(front, IDD_QUEST_DEFEAT_MONSTER);
            check(page.get<Combo>(IDC_MONSTER_COMBO).count() == 2, "the monsters are offered");
            chooseTarget(page, IDC_MONSTER_COMBO, index);
        };
    };
    const auto words = [](utf8::Text text) { return [text] { return text.bytes(); }; };
    const auto heroQuest = [&] { return new TQuestDefeatHero(link); };
    const auto monsterQuest = [&] { return new TQuestDefeatMonster(link); };
    const auto targetWords = [&] { return target; };
    const std::vector<QuestCase> cases = {
        { "a level", IDC_EXPERIENCE_LEVEL_RADIO, experienceLevel, [] { return new TQuestAchieveExperienceLevel(97); },
          words("97") },
        { "primary skills", IDC_PRIMARY_SKILL_LEVEL_RADIO, primarySkills,
          [] {
              TArray<i32, kNumPrimarySkills> levels(0);
              levels[ePriSkillDefense] = 3;
              levels[ePriSkillPower] = 12;
              return new TQuestAchievePrimarySkillLevel(levels);
          },
          words(THero::s_akPrimarySkillTraits[ePriSkillPower].m_name) },
        { "a hero to defeat", IDC_DEFEAT_HERO_RADIO, defeatHero(0), heroQuest, targetWords },
        { "a second hero", IDC_DEFEAT_HERO_RADIO, defeatHero(1), heroQuest, targetWords },
        { "a third hero", IDC_DEFEAT_HERO_RADIO, defeatHero(2), heroQuest, targetWords },
        { "a monster to defeat", IDC_DEFEAT_MONSTER_RADIO, defeatMonster(1), monsterQuest, targetWords },
        { "another monster", IDC_DEFEAT_MONSTER_RADIO, defeatMonster(0), monsterQuest, targetWords },
        { "artifacts", IDC_BRING_ARTIFACTS_RADIO,
          [&](Dialog& front, Script& script) { bringArtifacts(front, script, artifacts); },
          [&] { return new TQuestBringArtifacts(artifacts); },
          [&] { return std::string(akArtifactTraits[*artifacts.rbegin()].m_name.bytes()); } },
        { "creatures", IDC_BRING_CREATURES_RADIO, bringCreatures,
          [] {
              TQuestBringCreatures::TCreatures creatures;
              creatures[eCreaturePikeman] = 10;
              creatures[eCreatureAngel] = 9999;
              creatures[eCreatureGriffin] = 1;
              return new TQuestBringCreatures(creatures);
          },
          words("9999 ") },
        { "resources", IDC_BRING_RESOURCES_RADIO, bringResources,
          [] {
              TArray<u32, kNumGameResourceTypes> quantities(0);
              const u32 values[kNumGameResourceTypes] = { 0, 22, 333, 4444, 5, 66, 99999 };
              std::copy(std::begin(values), std::end(values), quantities.begin());
              return new TQuestBringResources(quantities);
          },
          words("99999 ") },
        { "a certain hero", IDC_BE_A_SPECIFIC_HERO_RADIO,
          [&](Dialog& front, Script&) {
              Dialog& page = panel(front, IDD_QUEST_BE_A_SPECIFIC_HERO);
              check(page.get<Combo>(IDC_CLASS_COMBO).count() == kNumHeroClasses, "every class is offered");
              choose(page, IDC_CLASS_COMBO, eClassWitch);
              check(page.get<Combo>(IDC_IDENTITY_COMBO).selected() == 0, "with its first hero");
              choose(page, IDC_IDENTITY_COMBO, 2);
              hero = static_cast<i32>(chosen(page, IDC_IDENTITY_COMBO));
              check(THero::s_akTraits[hero].m_class == eClassWitch, "the hero is of the class");
          },
          [&] { return new TQuestBeASpecificHero(hero); },
          [&] { return site.map.getHeroPrototype(THeroID(hero)).getName().bytes(); } },
        { "a player", IDC_BELONG_TO_A_SPECIFIC_PLAYER_RADIO,
          [](Dialog& front, Script&) {
              choose(panel(front, IDD_QUEST_BELONG_TO_A_SPECIFIC_PLAYER), IDC_PLAYER_COMBO, 6);
          },
          [] { return new TQuestBelongToASpecificPlayer(TPlayer(6)); }, words(akPlayerTraits[6].m_pName) },
    };
    for (const TMapObjectRef& ref : { site.hut, site.guard }) {
        i32 deadline = 0;
        for (const QuestCase& quest : cases) {
            // Another day for each quest.
            deadline += 1 + kNumDaysPerWeek + kNumDaysPerMonth;
            const std::string month = std::to_string(deadline / kNumDaysPerMonth + 1);
            const std::string week = std::to_string(deadline / kNumDaysPerWeek % kNumWeeksPerMonth + 1);
            const std::string day = std::to_string(deadline % kNumDaysPerWeek + 1);
            site.change(ref, "the quest: " + quest.name, [&](Dialog& front, Script& script) {
                open(script, front, IDC_EDIT_QUEST_BUTTON, [&](Dialog& editor) {
                    press(editor, quest.radio);
                    quest.step(editor, script);
                });
                check(contains(textOf(front, IDC_QUEST_EDIT), quest.words()),
                      "the quest is described: " + textOf(front, IDC_QUEST_EDIT));
                check(!textOf(front, IDC_MESSAGE_EDIT).empty() && !isUsable(front, IDC_MESSAGE_EDIT),
                      "it has a text that cannot be changed");
                if (!isChecked(front, IDC_DEADLINE_CHECK))
                    press(front, IDC_DEADLINE_CHECK);
                type(front, IDC_MONTH_EDIT, utf8::Text::fromBytes(month));
                type(front, IDC_WEEK_EDIT, utf8::Text::fromBytes(week));
                type(front, IDC_DAY_EDIT, utf8::Text::fromBytes(day));
            });
            const TQuestLocation& location = locationAt(site.map, ref);
            const std::unique_ptr<TQuest> expected(quest.expected());
            check(location.getPQuest() && TQuest::equivalent(*expected, *location.getPQuest()),
                  "the quest is as entered: " + quest.name);
            check(location.getDeadline() == deadline, "the deadline of the quest: " + quest.name);
            // The editors show it again.
            site.look(ref, [&](Dialog& front, Script& script) {
                checkEqual(textOf(front, IDC_MONTH_EDIT) + "/" + textOf(front, IDC_WEEK_EDIT) + "/"
                               + textOf(front, IDC_DAY_EDIT),
                           month + "/" + week + "/" + day, "the deadline is shown");
                open(script, front, IDC_EDIT_QUEST_BUTTON, [&](Dialog& editor) {
                    check(isChecked(editor, quest.radio), "the kind of the quest is shown: " + quest.name);
                    check(isUsable(editor, IDOK), "and can be confirmed");
                });
            });
        }
    }
}

// --- Rewards ------------------------------------------------------------------

using RewardCase = Case<TSeersHut::TReward>;

// A number between 1 and a limit of only nines.
void enterNumber(Dialog& page, i32 edit, i32 spin, const std::string& highest)
{
    type(page, edit, "0");
    leave(page);
    checkEqual(textOf(page, edit), "1", "a reward is at least 1");
    check(cannotType(page, edit, highest + "9"), "a reward has " + std::to_string(highest.size()) + " digits");
    type(page, edit, utf8::Text::fromBytes(highest));
    leave(page);
    checkEqual(textOf(page, edit), highest, "a reward is at most " + highest);
    type(page, edit, "50");
    step(page, spin, 5);
}

void rewards(Site& site)
{
    const auto number = [](i32 id, i32 edit, i32 spin, const char* highest) {
        return [=](Dialog& front, Script&) { enterNumber(panel(front, id), edit, spin, highest); };
    };
    const auto item = [](i32 id, i32 combo, intptr_t data) {
        return [=](Dialog& front, Script&) { chooseWith(panel(front, id), combo, data); };
    };
    const auto both = [](std::function<void(Dialog&, Script&)> first, std::function<void(Dialog&, Script&)> second) {
        return [=](Dialog& front, Script& script) {
            first(front, script);
            second(front, script);
        };
    };
    const auto words = [](utf8::Text text) { return [text] { return text.bytes(); }; };
    const std::vector<RewardCase> cases = {
        { "experience", IDC_EXPERIENCE_RADIO,
          number(IDD_REWARD_EXPERIENCE, IDC_EXPERIENCE_BONUS_EDIT, IDC_EXPERIENCE_BONUS_SPIN, "99999999"),
          [] { return new TSeersHut::TRewardExperience(55); }, words("55 ") },
        { "spell points", IDC_MANA_RADIO, number(IDD_REWARD_MANA, IDC_MANA_BONUS_EDIT, IDC_MANA_BONUS_SPIN, "999"),
          [] { return new TSeersHut::TRewardMana(55); }, words("55 ") },
        { "morale", IDC_MORALE_RADIO,
          [](Dialog& front, Script&) { press(panel(front, IDD_REWARD_MORALE), IDC_PLUS_THREE_RADIO); },
          [] { return new TSeersHut::TRewardMorale(3); }, words("3") },
        { "luck", IDC_LUCK_RADIO,
          [](Dialog& front, Script&) { press(panel(front, IDD_REWARD_LUCK), IDC_PLUS_TWO_RADIO); },
          [] { return new TSeersHut::TRewardLuck(2); }, words("2") },
        { "a resource", IDC_RESOURCE_RADIO,
          both(number(IDD_REWARD_RESOURCE, IDC_REWARD_QUANTITY_EDIT, IDC_REWARD_QUANTITY_SPIN, "99999"),
               item(IDD_REWARD_RESOURCE, IDC_RESOURCE_COMBO, eResourceGems)),
          [] { return new TSeersHut::TRewardResource(eResourceGems, 55); },
          words("55 " + akGameResourceTypeTraits[eResourceGems].m_name) },
        { "a primary skill", IDC_PRIMARY_SKILL_RADIO,
          both(number(IDD_REWARD_PRIMARY_SKILL, IDC_REWARD_BONUS_EDIT, IDC_REWARD_BONUS_SPIN, "99"),
               item(IDD_REWARD_PRIMARY_SKILL, IDC_REWARD_PRIMARY_SKILL_COMBO, ePriSkillKnowledge)),
          [] { return new TSeersHut::TRewardPrimarySkill(ePriSkillKnowledge, 55); },
          words("+55 " + THero::s_akPrimarySkillTraits[ePriSkillKnowledge].m_name) },
        { "a secondary skill", IDC_SECONDARY_SKILL_RADIO,
          both(item(IDD_REWARD_SECONDARY_SKILL, IDC_REWARD_SECONDARY_SKILL_COMBO, eSecSkillLuck),
               item(IDD_REWARD_SECONDARY_SKILL, IDC_REWARD_MASTERY_COMBO, eMasteryExpert)),
          [] { return new TSeersHut::TRewardSecondarySkill(eSecSkillLuck, eMasteryExpert); },
          words(THero::s_akSecondarySkillTraits[eSecSkillLuck].m_name) },
        { "an artifact", IDC_ARTIFACT_RADIO, item(IDD_REWARD_ARTIFACT, IDC_ARTIFACT_COMBO, eArtifactAngelicAlliance),
          [] { return new TSeersHut::TRewardArtifact(eArtifactAngelicAlliance); },
          words(akArtifactTraits[eArtifactAngelicAlliance].m_name) },
        { "a spell", IDC_SPELL_RADIO, item(IDD_REWARD_SPELL, IDC_SCROLL_SPELL_COMBO, eSpellPortal),
          [] { return new TSeersHut::TRewardSpell(eSpellPortal); }, words(akSpellTraits[eSpellPortal].m_name) },
        { "creatures", IDC_CREATURES_RADIO,
          both(number(IDD_REWARD_CREATURE, IDC_STACK_QUANTITY_EDIT, IDC_STACK_QUANTITY_SPIN, "9999"),
               item(IDD_REWARD_CREATURE, IDC_CREATURE_COMBO, eCreaturePixie)),
          [] { return new TSeersHut::TRewardCreature(TCreatureStack(eCreaturePixie, 55)); },
          words("55 " + GetArmyName(eCreaturePixie, 55)) },
    };
    i32 deadline = locationAt(site.map, site.hut).getDeadline();
    for (const RewardCase& reward : cases) {
        // The deadline moves by a day with each reward.
        const std::string day = std::to_string(++deadline % kNumDaysPerWeek + 1);
        site.change(site.hut, "the reward: " + reward.name, [&](Dialog& front, Script& script) {
            open(script, front, IDC_EDIT_REWARD_BUTTON, [&](Dialog& editor) {
                press(editor, reward.radio);
                reward.step(editor, script);
            });
            check(contains(textOf(front, IDC_QUEST_REWARD_STATIC), reward.words()),
                  "the reward is described: " + textOf(front, IDC_QUEST_REWARD_STATIC));
            type(front, IDC_WEEK_EDIT, utf8::Text::number(deadline / kNumDaysPerWeek % kNumWeeksPerMonth + 1));
            type(front, IDC_MONTH_EDIT, utf8::Text::number(deadline / kNumDaysPerMonth + 1));
            type(front, IDC_DAY_EDIT, utf8::Text::fromBytes(day));
        });
        const TSeersHut& hut = *hutAt(site.map, site.hut);
        const std::unique_ptr<TSeersHut::TReward> expected(reward.expected());
        check(hut.getPQuestReward() && TSeersHut::TReward::equivalent(*expected, *hut.getPQuestReward()),
              "the reward is as entered: " + reward.name);
        check(hut.getDeadline() == deadline, "the deadline beside the reward: " + reward.name);
        site.look(site.hut, [&](Dialog& front, Script& script) {
            open(script, front, IDC_EDIT_REWARD_BUTTON, [&](Dialog& editor) {
                check(isChecked(editor, reward.radio), "the kind of the reward is shown: " + reward.name);
            });
        });
    }

    // A reward by itself, and none.
    site.change(site.hut, "no reward", [](Dialog& front, Script& script) {
        open(script, front, IDC_EDIT_REWARD_BUTTON, [](Dialog& editor) { press(editor, IDC_NONE_RADIO); });
        checkEqual(textOf(front, IDC_QUEST_REWARD_STATIC), kNoRewardStr.bytes(), "no reward");
    });
    check(!hutAt(site.map, site.hut)->getPQuestReward(), "the hut has no reward");
    site.change(site.hut, "a reward alone", [](Dialog& front, Script& script) {
        open(script, front, IDC_EDIT_REWARD_BUTTON, [](Dialog& editor) { press(editor, IDC_LUCK_RADIO); });
    });
}

// Cancel in one of the two editors, and OK in the dialog itself.
void cancelledEditors(Site& site)
{
    const std::string before = unpackedBytes(site.map);
    const bool changed = site.play(site.hut, [](Dialog& front, Script& script) {
        const std::string quest = textOf(front, IDC_QUEST_EDIT);
        const std::string reward = textOf(front, IDC_QUEST_REWARD_STATIC);
        for (const i32 radio : std::initializer_list<i32>{ IDC_NONE_RADIO, IDC_EXPERIENCE_LEVEL_RADIO })
            open(script, front, IDC_EDIT_QUEST_BUTTON, [radio](Dialog& editor) { press(editor, radio); }, IDCANCEL);
        for (const i32 radio : std::initializer_list<i32>{ IDC_NONE_RADIO, IDC_EXPERIENCE_RADIO })
            open(script, front, IDC_EDIT_REWARD_BUTTON, [radio](Dialog& editor) { press(editor, radio); }, IDCANCEL);
        checkEqual(textOf(front, IDC_QUEST_EDIT), quest, "the quest stays");
        checkEqual(textOf(front, IDC_QUEST_REWARD_STATIC), reward, "the reward stays");
        press(front, IDOK);
    });
    check(!changed, "Cancel in the editors changes nothing");
    checkSame(before, unpackedBytes(site.map), "Cancel in the editors");
}

// --- The deadline ---------------------------------------------------------------

void deadline(Site& site)
{
    const auto& days = [&] { return locationAt(site.map, site.guard).getDeadline(); };
    site.change(site.guard, "no deadline", [](Dialog& front, Script&) {
        press(front, IDC_DEADLINE_CHECK);
        for (const i32 id : { IDC_MONTH_EDIT, IDC_WEEK_EDIT, IDC_DAY_EDIT })
            check(textOf(front, id).empty() && !isUsable(front, id), "no deadline has no numbers");
    });
    check(days() == QUEST_NO_DEADLINE, "the deadline is gone");
    site.change(site.guard, "the first deadline", [](Dialog& front, Script&) {
        press(front, IDC_DEADLINE_CHECK);
        for (const i32 id : { IDC_MONTH_EDIT, IDC_WEEK_EDIT, IDC_DAY_EDIT })
            check(textOf(front, id) == "1" && isUsable(front, id), "a new deadline starts with 1");
    });
    check(days() == 0, "the first day");
    site.change(site.guard, "the last deadline", [](Dialog& front, Script&) {
        const struct {
            i32 edit;
            i32 spin;
            utf8::View tooMuch;
            utf8::View highest;
        } fields[] = { { IDC_MONTH_EDIT, IDC_MONTH_SPIN, nullptr, "99" },
                       { IDC_WEEK_EDIT, IDC_WEEK_SPIN, "5", "4" },
                       { IDC_DAY_EDIT, IDC_DAY_SPIN, "9", "7" } };
        for (const auto& field : fields) {
            type(front, field.edit, "0");
            leave(front);
            checkEqual(textOf(front, field.edit), "1", "the lowest number");
            step(front, field.spin, 1);
            checkEqual(textOf(front, field.edit), "2", "the arrows");
            check(cannotType(front, field.edit, "100"), "no more digits than the highest number has");
            type(front, field.edit, field.tooMuch ? field.tooMuch : field.highest);
            leave(front);
            checkEqual(textOf(front, field.edit), std::string(field.highest.bytes()), "the highest number");
        }
    });
    check(days() == 98 * 28 + 3 * 7 + 6, "the last day");
}

// --- The three texts --------------------------------------------------------------

void messages(Site& site)
{
    const TMapObjectRef& ref = site.guard;
    const std::string names[] = { kProposalMessageStr.bytes(), kProgressMessageStr.bytes(), kCompletionMessageStr.bytes() };
    for (i32 message = 0; message < TQuestLocation::s_kNumMessages; ++message) {
        const std::string text = "Text " + std::to_string(message) + "\n\n100% of it";
        std::string shown = "Text " + std::to_string(message) + "\r\n\r\n100% of it";
        site.change(ref, "the text " + names[message], [&](Dialog& front, Script&) {
            checkEqual(front.get<TabStrip>(IDC_MESSAGE_TAB).tabText(message).bytes(), names[message], "the tab");
            choose(front, IDC_MESSAGE_TAB, message);
            const std::string usual = textOf(front, IDC_MESSAGE_EDIT);
            press(front, IDC_CUSTOMIZE_MESSAGE_CHECK);
            checkEqual(textOf(front, IDC_MESSAGE_EDIT), usual, "a text of its own starts with the usual one");
            type(front, IDC_MESSAGE_EDIT, "  ");
            check(!isUsable(front, IDOK), "a blank text holds OK off");
            press(front, IDC_CUSTOMIZE_MESSAGE_CHECK);
            check(isUsable(front, IDOK) && textOf(front, IDC_MESSAGE_EDIT) == usual, "the usual text is back");
            press(front, IDC_CUSTOMIZE_MESSAGE_CHECK);
            type(front, IDC_MESSAGE_EDIT, "");
            check(!isUsable(front, IDOK), "no text holds OK off");
            type(front, IDC_MESSAGE_EDIT, utf8::Text::fromBytes(shown));
            check(isUsable(front, IDOK), "a text does not");
            // The other texts have their own.
            choose(front, IDC_MESSAGE_TAB, (message + 1) % TQuestLocation::s_kNumMessages);
            choose(front, IDC_MESSAGE_TAB, message);
            checkEqual(textOf(front, IDC_MESSAGE_EDIT), shown, "the text stays behind its tab");
        });
        for (i32 other = 0; other < TQuestLocation::s_kNumMessages; ++other)
            check(locationAt(site.map, ref).getMessage(static_cast<u32>(other)).empty() == (other > message),
                  "only the changed texts are in the map");
        checkEqual(locationAt(site.map, ref).getMessage(static_cast<u32>(message)).bytes(), text, "the text in the map");
    }

    // Two blank texts hold OK off until both are filled.
    site.look(ref, [](Dialog& front, Script&) {
        for (const i32 message : { 0, 2 }) {
            choose(front, IDC_MESSAGE_TAB, message);
            type(front, IDC_MESSAGE_EDIT, "");
        }
        for (const i32 message : { 0, 2 }) {
            check(!isUsable(front, IDOK), "a blank text is left");
            choose(front, IDC_MESSAGE_TAB, message);
            type(front, IDC_MESSAGE_EDIT, "x");
        }
        check(isUsable(front, IDOK), "no blank text is left");
    });

    // Another quest changes the usual texts and leaves the player's own.
    site.change(ref, "the usual completion text", [&](Dialog& front, Script& script) {
        choose(front, IDC_MESSAGE_TAB, 2);
        press(front, IDC_CUSTOMIZE_MESSAGE_CHECK);
        std::string before = textOf(front, IDC_MESSAGE_EDIT);
        for (const i32 player : { 0, 1 }) {
            open(script, front, IDC_EDIT_QUEST_BUTTON, [player](Dialog& editor) {
                press(editor, IDC_BELONG_TO_A_SPECIFIC_PLAYER_RADIO);
                choose(panel(editor, IDD_QUEST_BELONG_TO_A_SPECIFIC_PLAYER), IDC_PLAYER_COMBO, player);
            });
            const std::string now = textOf(front, IDC_MESSAGE_EDIT);
            check(now != before && contains(now, std::string(akPlayerTraits[player].m_pColorName.bytes())),
                  "the usual text follows the quest");
            before = now;
        }
        choose(front, IDC_MESSAGE_TAB, 0);
        checkEqual(textOf(front, IDC_MESSAGE_EDIT), "Text 0\r\n\r\n100% of it", "a text of its own does not");
    });
    check(locationAt(site.map, ref).getMessage(2).empty(), "the usual text is not in the map");
    check(!locationAt(site.map, ref).getMessage(1).empty(), "the other texts are");
}

// --- No quest -------------------------------------------------------------------------

// Without a quest there is no deadline, no text and no reward.
void noQuest(Site& site)
{
    for (const TMapObjectRef& ref : { site.hut, site.guard }) {
        site.change(ref, "no quest", [](Dialog& front, Script& script) {
            // A blank text goes with the quest.
            choose(front, IDC_MESSAGE_TAB, 1);
            if (!isChecked(front, IDC_CUSTOMIZE_MESSAGE_CHECK))
                press(front, IDC_CUSTOMIZE_MESSAGE_CHECK);
            type(front, IDC_MESSAGE_EDIT, "");
            open(script, front, IDC_EDIT_QUEST_BUTTON, [](Dialog& editor) { press(editor, IDC_NONE_RADIO); });
            check(isUsable(front, IDOK), "OK can be pressed again");
            checkEqual(textOf(front, IDC_QUEST_EDIT), kNoQuestStr.bytes(), "no quest");
            check(textOf(front, IDC_MESSAGE_EDIT).empty() && textOf(front, IDC_MONTH_EDIT).empty(), "nothing is left");
            for (const i32 id : std::initializer_list<i32>{ IDC_DEADLINE_CHECK, IDC_MONTH_EDIT, IDC_MESSAGE_TAB,
                                                            IDC_CUSTOMIZE_MESSAGE_CHECK, IDC_MESSAGE_EDIT })
                check(!isUsable(front, id), "nothing but the quest can be edited");
            if (front.find(IDC_EDIT_REWARD_BUTTON))
                check(!isUsable(front, IDC_EDIT_REWARD_BUTTON)
                          && textOf(front, IDC_QUEST_REWARD_STATIC) == kNoRewardStr.bytes(),
                      "the reward goes, too");
        });
        const TQuestLocation& location = locationAt(site.map, ref);
        check(!location.getPQuest() && location.getDeadline() == QUEST_NO_DEADLINE,
              "the quest and its deadline are gone");
        for (u32 message = 0; message < TQuestLocation::s_kNumMessages; ++message)
            check(location.getMessage(message).empty(), "and its texts");
    }
    check(!hutAt(site.map, site.hut)->getPQuestReward(), "and the reward");
    site.look(site.hut, [](Dialog& front, Script& script) {
        check(!isUsable(front, IDC_EDIT_REWARD_BUTTON) && !isUsable(front, IDC_DEADLINE_CHECK),
              "a hut without a quest");
        open(script, front, IDC_EDIT_QUEST_BUTTON, [](Dialog& editor) {
            check(isChecked(editor, IDC_NONE_RADIO) && isUsable(editor, IDOK), "no quest is a choice");
            press(editor, IDC_EXPERIENCE_LEVEL_RADIO);
        });
        check(isUsable(front, IDC_EDIT_REWARD_BUTTON) && isUsable(front, IDC_DEADLINE_CHECK),
              "a quest allows the rest");
    });
}

// --- The older versions of the game ---------------------------------------------------

// The radios of the quest editor that a map of a version has.
void offeredQuests(Site& site, const std::set<i32>& radios)
{
    site.look(site.hut, [&radios](Dialog& front, Script& script) {
        open(script, front, IDC_EDIT_QUEST_BUTTON, [&radios](Dialog& editor) {
            for (const Button* radio : editor.get<Button>(IDC_NONE_RADIO).group())
                check(radio->isUsable() == (radios.count(radio->id()) != 0),
                      "whether the version has the quest \"" + radio->text().bytes() + "\"");
        });
    });
}

// The first game asks for one artifact, without a deadline or other texts.
void firstGame()
{
    Site site(GAME_VERSION_ROE);
    offeredQuests(site, { IDC_NONE_RADIO, IDC_BRING_ARTIFACTS_RADIO });
    TArtifact artifact = eArtifactNone;
    site.change(site.hut, "a quest of the first game", [&](Dialog& front, Script& script) {
        open(script, front, IDC_EDIT_QUEST_BUTTON, [&](Dialog& editor) {
            press(editor, IDC_BRING_ARTIFACTS_RADIO);
            Dialog& page = panel(editor, IDD_QUEST_BRING_ARTIFACTS);
            open(script, page, IDC_QUEST_ADD_BUTTON, [&](Dialog& picker) {
                const List& list = picker.get<List>(IDC_ARTIFACT_LIST);
                for (i32 index = 0; index < list.count(); ++index)
                    check(list.itemData(index) < kNumRoEArtifacts, "an artifact of the first game");
                choose(picker, IDC_ARTIFACT_LIST, 20);
                artifact = TArtifact(chosen(picker, IDC_ARTIFACT_LIST));
            });
            check(!isUsable(page, IDC_QUEST_ADD_BUTTON), "a quest is for one artifact");
        });
        check(!isUsable(front, IDC_DEADLINE_CHECK) && !isUsable(front, IDC_CUSTOMIZE_MESSAGE_CHECK),
              "the first game has no deadline and no other texts");
        choose(front, IDC_MESSAGE_TAB, 1);
        check(contains(textOf(front, IDC_MESSAGE_EDIT), std::string(akArtifactTraits[artifact].m_name.bytes()))
                  && !isUsable(front, IDC_MESSAGE_EDIT) && !isUsable(front, IDC_CUSTOMIZE_MESSAGE_CHECK),
              "its texts can be read");
        open(script, front, IDC_EDIT_REWARD_BUTTON, [](Dialog& editor) {
            press(editor, IDC_CREATURES_RADIO);
            check(panel(editor, IDD_REWARD_CREATURE).get<Combo>(IDC_CREATURE_COMBO).itemWith(eCreaturePixie) == -1,
                  "a creature of the expansion");
        });
    });
    const TQuestBringArtifacts expected(std::multiset<TArtifact>{ artifact });
    check(TQuest::equivalent(expected, *hutAt(site.map, site.hut)->getPQuest()), "the quest of the first game");
}

// --- What the original gets wrong, and what it did not expect ----------------------------

// The editor of an old quest with seven creatures has room for an eighth, and
// cannot remove all before.
void eighthCreature(Site& site)
{
    TQuestBringCreatures::TCreatures creatures;
    for (i32 creature = 0; creature < kNumArmyStacks; ++creature)
        creatures[TCreatureType(creature)] = 1;
    site.map.setQuest(site.guard, std::auto_ptr<TQuest>(new TQuestBringCreatures(creatures)));
    site.change(site.guard, "an eighth creature", [](Dialog& front, Script& script) {
        open(script, front, IDC_EDIT_QUEST_BUTTON, [&script](Dialog& editor) {
            Dialog& page = panel(editor, IDD_QUEST_BRING_CREATURES);
            check(!isUsable(page, IDC_QUEST_REMOVE_ALL_BUTTON), "seven creatures cannot be removed at once");
            open(script, page, IDC_QUEST_ADD_BUTTON, [](Dialog&) {});
            check(!isUsable(page, IDC_QUEST_ADD_BUTTON) && isUsable(page, IDC_QUEST_REMOVE_ALL_BUTTON),
                  "after the eighth they can");
        });
    });
    const auto& quest = dynamic_cast<const TQuestBringCreatures&>(*locationAt(site.map, site.guard).getPQuest());
    check(quest.getCreatures().size() == kNumArmyStacks + 1, "the quest is for eight creatures");
}

// In the original a blank text holds OK off only once it is changed.
void blankText(Site& site)
{
    site.object<TQuestGuard>(site.guard).setMessage(0, " ");
    const bool changed = site.play(site.guard, [](Dialog& front, Script&) {
        check(isChecked(front, IDC_CUSTOMIZE_MESSAGE_CHECK) && textOf(front, IDC_MESSAGE_EDIT) == " ",
              "the blank text");
        check(isUsable(front, IDOK) == !map_test::kFixesBugs, "OK for the blank text of the map");
        press(front, map_test::kFixesBugs ? IDCANCEL : IDOK);
    });
    check(!changed, "the blank text of the map stays");
    site.look(site.guard, [](Dialog& front, Script&) {
        type(front, IDC_MESSAGE_EDIT, "  ");
        check(!isUsable(front, IDOK), "another blank text holds OK off");
        type(front, IDC_MESSAGE_EDIT, "A text");
        check(isUsable(front, IDOK), "a text lets it go");
    });
}

// In the original a new owner for a hero clears the quests to defeat this hero.
void newOwner(Site& site)
{
    const auto hero = [&site]() -> const THero& { return dynamic_cast<const THero&>(*site.map.getPObject(site.knight)); };
    site.map.setQuest(site.guard, std::auto_ptr<TQuest>(new TQuestDefeatHero(hero().getLinkID())));
    site.map.setHeroOwner(site.knight.getBSecondLayer(), site.knight.getObjectID(), TPlayer(3));
    check(hero().getOwner() == TPlayer(3), "the hero's new owner");
    check((locationAt(site.map, site.guard).getPQuest() != nullptr) == map_test::kFixesBugs,
          "the quest to defeat a hero with a new owner");
}

// Another program can give a hut what the lists do not offer. It stays until
// the player chooses something.
void strangeValues(Site& site)
{
    const auto first = [](i32 count, const std::function<bool(i32)>& isWanted) {
        i32 index = 0;
        while (index < count && !isWanted(index))
            ++index;
        check(index < count, "the lists do not offer everything: " + std::to_string(count));
        return index;
    };
    const i32 creature = first(kNumCreatureTypes, [](i32 type) { return akCreatureTypeTraits[type].level < 0; });
    const i32 spell =
        first(kNumSpells, [](i32 id) { return (akSpellTraits[id].m_flags & SPELL_FLAG_DISABLED_BY_DEFAULT) != 0; });
    const i32 hero =
        first(kNumHeroes, [](i32 id) { return !THero::s_akTraits[id].m_gameVersions.test(GAME_VERSION_SOD); });
    site.map.setQuest(site.hut, std::auto_ptr<TQuest>(new TQuestBeASpecificHero(hero)));

    const auto confirm = [&site](i32 button, i32 page, i32 list, i32 item) {
        return site.play(site.hut, [=](Dialog& front, Script& script) {
            open(script, front, button, [=](Dialog& editor) {
                check(panel(editor, page).get<Combo>(list).selected() == -1, "nothing is chosen for a strange value");
                if (item != -1)
                    choose(panel(editor, page), list, item);
            });
            press(front, IDOK);
        });
    };
    using Reward = std::auto_ptr<TSeersHut::TReward>;
    const struct {
        std::string name;
        std::function<Reward()> reward;
        i32 page;
        i32 list;
    } strange[] = {
        { "the Grail", [] { return Reward(new TSeersHut::TRewardArtifact(eArtifactHolyGrail)); }, IDD_REWARD_ARTIFACT,
          IDC_ARTIFACT_COMBO },
        { "a spell that no scroll has", [&] { return Reward(new TSeersHut::TRewardSpell(SpellID(spell))); },
          IDD_REWARD_SPELL, IDC_SCROLL_SPELL_COMBO },
        { "a creature of no level",
          [&] { return Reward(new TSeersHut::TRewardCreature(TCreatureStack(TCreatureType(creature), 5))); },
          IDD_REWARD_CREATURE, IDC_CREATURE_COMBO },
    };
    for (const auto& value : strange) {
        site.object<TSeersHut>(site.hut).setReward(value.reward());
        const std::string before = unpackedBytes(site.map);
        check(!confirm(IDC_EDIT_REWARD_BUTTON, value.page, value.list, -1), value.name + " stays");
        checkSame(before, unpackedBytes(site.map), value.name);
        check(confirm(IDC_EDIT_REWARD_BUTTON, value.page, value.list, 0), "another reward takes its place");
    }
    for (const i32 bonus : { 0, 4 }) {
        site.object<TSeersHut>(site.hut).setReward(Reward(new TSeersHut::TRewardMorale(bonus)));
        const bool changed = site.play(site.hut, [](Dialog& front, Script& script) {
            open(script, front, IDC_EDIT_REWARD_BUTTON, [](Dialog& editor) {
                check(panel(editor, IDD_REWARD_MORALE).radio(IDC_PLUS_ONE_RADIO) == -1, "no button is on");
            });
            press(front, IDOK);
        });
        check(!changed, "a strange morale stays");
    }
    const std::string before = unpackedBytes(site.map);
    check(!confirm(IDC_EDIT_QUEST_BUTTON, IDD_QUEST_BE_A_SPECIFIC_HERO, IDC_IDENTITY_COMBO, -1),
          "a hero of another version stays");
    checkSame(before, unpackedBytes(site.map), "a hero of another version");
    check(confirm(IDC_EDIT_QUEST_BUTTON, IDD_QUEST_BE_A_SPECIFIC_HERO, IDC_IDENTITY_COMBO, 0),
          "another hero is chosen");

    site.map.setQuest(site.hut, std::auto_ptr<TQuest>(new TQuestBelongToASpecificPlayer(TPlayer(200))));
    const std::string stranger = unpackedBytes(site.map);
    check(!confirm(IDC_EDIT_QUEST_BUTTON, IDD_QUEST_BELONG_TO_A_SPECIFIC_PLAYER, IDC_PLAYER_COMBO, -1),
          "a player that does not exist stays");
    checkSame(stranger, unpackedBytes(site.map), "a player that does not exist");

    // The properties of a hut do not open for these, so the quest's own dialog
    // does.
    const u32 lacking = 12345;
    const auto keeps = [&site](const TQuest& quest) {
        Script script;
        Desktop desktop(script, kMapEditorResources);
        TEditQuestDlg dialog(&quest, &site.map);
        script.then([](Dialog& front) { press(front, IDOK); });
        dialog.run();
        return dialog.getQuest();
    };
    check(dynamic_cast<const TQuestDefeatHero&>(*keeps(TQuestDefeatHero(lacking))).getHeroLinkID() == lacking,
          "a hero that is not on the map stays");
    check(dynamic_cast<const TQuestDefeatMonster&>(*keeps(TQuestDefeatMonster(lacking))).getMonsterLinkID() == lacking,
          "a monster that is not on the map stays");
}

}

void edits()
{
    Site site(GAME_VERSION_SOD);
    quests(site);
    rewards(site);
    cancelledEditors(site);
    deadline(site);
    messages(site);
    noQuest(site);
    eighthCreature(site);
    blankText(site);
    strangeValues(site);
    newOwner(site);

    Site expansion(GAME_VERSION_AB);
    offeredQuests(expansion, { IDC_NONE_RADIO, IDC_EXPERIENCE_LEVEL_RADIO, IDC_PRIMARY_SKILL_LEVEL_RADIO,
                               IDC_DEFEAT_HERO_RADIO, IDC_DEFEAT_MONSTER_RADIO, IDC_BRING_ARTIFACTS_RADIO,
                               IDC_BRING_CREATURES_RADIO, IDC_BRING_RESOURCES_RADIO });
    firstGame();
    std::printf("%6d checks\n", g_checked);
}

}
