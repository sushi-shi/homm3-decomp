#include "../dialogs/Hand.h"
#include "dialogs_quests.h"

#include <array>
#include <cstdio>
#include <set>

#include "questtype.h"
#include "Dialogs/Layout.h"
#include "Dialogs/WindowPainter.h"
#include "Editor/QuestGuardPropsDlg.h"
#include "Editor/Resources.h"
#include "Editor/SeersHutPropsDlg.h"

using namespace dialogs;
using map_test::check;
using map_test::checkSame;
using map_test::fail;
using map_test::unpackedBytes;

namespace quests_test {

// --- Opening an object's properties ------------------------------------------

std::vector<TMapObjectRef> questLocationsOf(const TGameMap& map)
{
    std::vector<TMapObjectRef> objects;
    for (const bool secondLayer : { false, true }) {
        if (secondLayer && !map.isTwoLayer())
            continue;
        const TGameMap::TLayer& layer = map.getLayer(secondLayer);
        for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id)
            if (dynamic_cast<const TQuestLocation*>(layer.getPObject(*id)))
                objects.push_back(TMapObjectRef(secondLayer, *id));
    }
    return objects;
}

const TQuestLocation& locationAt(const TGameMap& map, const TMapObjectRef& ref)
{
    return dynamic_cast<const TQuestLocation&>(*map.getPObject(ref));
}

const TSeersHut* hutAt(const TGameMap& map, const TMapObjectRef& ref)
{
    return dynamic_cast<const TSeersHut*>(map.getPObject(ref));
}

std::string nameOf(const TGameMap& map, const TMapObjectRef& ref)
{
    const TTilePoint place = map.getObjectLoc(ref);
    return map.getPObject(ref)->getTypeName().bytes() + " at " + std::to_string(place.x()) + "," + std::to_string(place.y())
        + "," + std::to_string(ref.getBSecondLayer());
}

i32 kindOf(const TQuest* quest)
{
    struct Visitor : TQuest::TVisitor {
        void visit(const TQuestAchieveExperienceLevel&) override { kind = eQuestAchieveExperienceLevel; }
        void visit(const TQuestAchievePrimarySkillLevel&) override { kind = eQuestAchievePrimarySkillLevel; }
        void visit(const TQuestDefeatHero&) override { kind = eQuestDefeatHero; }
        void visit(const TQuestDefeatMonster&) override { kind = eQuestDefeatMonster; }
        void visit(const TQuestBringArtifacts&) override { kind = eQuestBringArtifacts; }
        void visit(const TQuestBringCreatures&) override { kind = eQuestBringCreatures; }
        void visit(const TQuestBringResources&) override { kind = eQuestBringResources; }
        void visit(const TQuestBeASpecificHero&) override { kind = eQuestBeASpecificHero; }
        void visit(const TQuestBelongToASpecificPlayer&) override { kind = eQuestBelongToASpecificPlayer; }
        i32 kind = eQuestNone;
    } visitor;
    if (quest)
        quest->accept(visitor);
    return visitor.kind;
}

i32 kindOf(const TSeersHut::TReward* reward)
{
    struct Visitor : TSeersHut::TReward::TVisitor {
        void visit(const TSeersHut::TRewardExperience&) override { kind = eRewardExperience; }
        void visit(const TSeersHut::TRewardMana&) override { kind = eRewardMana; }
        void visit(const TSeersHut::TRewardMorale&) override { kind = eRewardMorale; }
        void visit(const TSeersHut::TRewardLuck&) override { kind = eRewardLuck; }
        void visit(const TSeersHut::TRewardResource&) override { kind = eRewardResource; }
        void visit(const TSeersHut::TRewardPrimarySkill&) override { kind = eRewardPrimarySkill; }
        void visit(const TSeersHut::TRewardSecondarySkill&) override { kind = eRewardSecondarySkill; }
        void visit(const TSeersHut::TRewardArtifact&) override { kind = eRewardArtifact; }
        void visit(const TSeersHut::TRewardSpell&) override { kind = eRewardSpell; }
        void visit(const TSeersHut::TRewardCreature&) override { kind = eRewardCreature; }
        i32 kind = eRewardNone;
    } visitor;
    if (reward)
        reward->accept(&visitor);
    return visitor.kind;
}

bool edit(TGameMap& map, const TMapObjectRef& ref, Script& script, const Step& step)
{
    TGameMap copy(map);
    const auto open = [&](auto&& dialog) {
        script.then(step);
        dialog.run();
        if (!script.isDone())
            throw std::logic_error("the dialog closed too soon");
        return dialog.wasModified();
    };
    const bool changed = hutAt(map, ref) ? open(TSeersHutPropsDlg(&copy, ref.getBSecondLayer(), ref.getObjectID()))
                                         : open(TQuestGuardPropsDlg(&copy, ref.getBSecondLayer(), ref.getObjectID()));
    if (changed)
        map = copy;
    return changed;
}

Dialog& panel(Dialog& parent, i32 id)
{
    return parent.get<Dialog>(id);
}

const QuestList kQuestLists[2] = {
    { eQuestBringArtifacts, IDD_QUEST_BRING_ARTIFACTS, IDC_ARTIFACT_LIST },
    { eQuestBringCreatures, IDD_QUEST_BRING_CREATURES, IDC_QUEST_CREATURE_LIST },
};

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

const char* const kQuestNames[kNumQuestTypes] = {
    "no quest",        "an experience level", "primary skills", "defeat a hero",   "defeat a monster",
    "bring artifacts", "bring creatures",     "bring resources", "be a certain hero", "belong to a player",
};

const char* const kRewardNames[kNumRewardTypes] = {
    "no reward",       "experience", "spell points", "morale", "luck",      "a resource", "a primary skill",
    "a secondary skill", "an artifact", "a spell",    "creatures",
};

struct Counts {
    i32 huts = 0;
    i32 guards = 0;
    i32 deadlines = 0;
    i32 messages = 0;
    std::array<i32, kNumQuestTypes> quests{};
    std::array<i32, kNumRewardTypes> rewards{};

    void add(const TGameMap& map, const TMapObjectRef& ref)
    {
        const TQuestLocation& location = locationAt(map, ref);
        const TSeersHut* hut = hutAt(map, ref);
        ++(hut ? huts : guards);
        deadlines += location.getDeadline() != QUEST_NO_DEADLINE;
        for (u32 message = 0; message < TQuestLocation::s_kNumMessages; ++message)
            messages += !location.getMessage(message).empty();
        ++quests[static_cast<size_t>(kindOf(location.getPQuest()))];
        if (hut)
            ++rewards[static_cast<size_t>(kindOf(hut->getPQuestReward()))];
    }

    void print() const
    {
        std::printf("%6d seer's huts and %d quest guards, %d with a deadline, %d texts of their own\n", huts, guards,
                    deadlines, messages);
        for (size_t kind = 0; kind < quests.size(); ++kind)
            std::printf("%6d %s\n", quests[kind], kQuestNames[kind]);
        for (size_t kind = 0; kind < rewards.size(); ++kind)
            std::printf("%6d with the reward: %s\n", rewards[kind], kRewardNames[kind]);
    }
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

// Walks through the dialog of an object: every message, every page of the quest
// editor and of the reward editor, and the dialog of every artifact and creature
// that the quest asks for. All of them are closed with OK.
class Walk {
public:
    // Runs for every dialog, again for each of its messages or pages. A page is
    // not the object's own if its quest or reward is of another kind.
    using Look = std::function<void(Dialog& front, bool own)>;

    Walk(Script& script, Look look) : m_script(script), m_look(std::move(look)) {}

    void operator()(Dialog& front)
    {
        const i32 messages = front.get<TabStrip>(IDC_MESSAGE_TAB).count();
        const bool hasQuest = front.control(IDC_MESSAGE_TAB).isUsable();
        for (i32 message = messages; hasQuest && message > 0;) {
            choose(front, IDC_MESSAGE_TAB, --message);
            m_look(front, true);
        }
        if (!hasQuest)
            m_look(front, true);
        open(front, IDC_EDIT_QUEST_BUTTON, [this](Dialog& quest) { walkQuest(quest); });
        if (front.find(IDC_EDIT_REWARD_BUTTON) && front.control(IDC_EDIT_REWARD_BUTTON).isUsable())
            open(front, IDC_EDIT_REWARD_BUTTON, [this](Dialog& reward) { walkPages(reward); });
        press(front, IDOK);
    }

    i32 items() const { return m_items; }

private:
    void open(Dialog& from, i32 button, const Step& step)
    {
        m_script.then(step);
        press(from, button);
    }

    void walkQuest(Dialog& front)
    {
        for (const QuestList& quest : kQuestLists) {
            if (front.radio(IDC_NONE_RADIO) != quest.kind)
                continue;
            Dialog& page = panel(front, quest.panel);
            const List& list = page.get<List>(quest.list);
            for (i32 index = 0; index < list.count(); ++index) {
                choose(page, quest.list, index);
                open(page, IDC_QUEST_EDIT_BUTTON, [this](Dialog& item) {
                    m_look(item, true);
                    press(item, IDOK);
                });
                check(list.selected() == index, "an artifact or a creature stays in its place");
                ++m_items;
            }
        }
        walkPages(front);
    }

    // The page of the quest or the reward last, so that OK takes it.
    void walkPages(Dialog& front)
    {
        m_look(front, true);
        const i32 kind = front.radio(IDC_NONE_RADIO);
        const std::vector<Button*> radios = front.get<Button>(IDC_NONE_RADIO).group();
        for (const Button* radio : radios) {
            if (!radio->isUsable() || radio == radios[static_cast<size_t>(kind)])
                continue;
            press(front, radio->id());
            m_look(front, false);
        }
        press(front, radios[static_cast<size_t>(kind)]->id());
        press(front, IDOK);
    }

    Script& m_script;
    Look m_look;
    i32 m_items = 0;
};

// Opens each object's properties, confirms them as they are, and compares
// the saved map with that of the model alone.
void unchanged()
{
    Player script;
    Desktop desktop(script, kMapEditorResources);
    Counts counts;
    Walk walk(script, [](Dialog&, bool) {});
    forEachMap([&](const std::string& name, TGameMap& map) {
        const std::string saved = unpackedBytes(map);
        for (const TMapObjectRef& ref : questLocationsOf(map)) {
            counts.add(map, ref);
            if (edit(map, ref, script, std::ref(walk)))
                fail("%s: OK changed the %s", name.c_str(), nameOf(map, ref).c_str());
        }
        checkSame(saved, unpackedBytes(map), name);
    });
    counts.print();
    std::printf("%6d artifacts and creatures of quests\n", walk.items());
}

// --- Every object changed and changed back ---------------------------------------

i32 differentBytes(const std::string& left, const std::string& right)
{
    i32 count = 0;
    for (size_t at = 0; at < left.size(); ++at)
        count += left[at] != right[at];
    return count;
}

// Changes one thing in the dialog of each object with a quest: the deadline, or
// in a map of the first game, which has none, the artifact of the quest. Then
// everything else that the dialogs hold goes into the map with it. The second
// time it changes it back. The quest and the reward are confirmed in their own
// dialogs, too.
void rewritten()
{
    Player script;
    Desktop desktop(script, kMapEditorResources);
    i32 changed = 0;
    i32 withoutQuest = 0;
    forEachMap([&](const std::string& name, TGameMap& map) {
        const std::string saved = unpackedBytes(map);
        const bool hasDeadlines = map.getVersion() >= GAME_VERSION_AB;
        // The row of each quest's artifact in the list of all, by the object.
        std::vector<i32> artifacts;
        const auto confirm = [](Dialog& front) { press(front, IDOK); };
        const auto changeArtifact = [&](Dialog& front, size_t object, bool back) {
            const i32 now = front.get<List>(IDC_ARTIFACT_LIST).selected();
            if (!back)
                artifacts.push_back(now);
            choose(front, IDC_ARTIFACT_LIST, back ? artifacts[object] : now == 0 ? 1 : now - 1);
            press(front, IDOK);
        };
        const auto pass = [&](bool back) {
            i32 objects = 0;
            for (const TMapObjectRef& ref : questLocationsOf(map)) {
                if (!locationAt(map, ref).getPQuest())
                    continue;
                const bool different = edit(map, ref, script, [&](Dialog& front) {
                    if (hasDeadlines) {
                        press(front, IDC_DEADLINE_CHECK);
                        script.then(confirm);
                    } else {
                        script.then([&](Dialog& quest) {
                            Dialog& page = panel(quest, IDD_QUEST_BRING_ARTIFACTS);
                            choose(page, IDC_ARTIFACT_LIST, 0);
                            script.then([&](Dialog& picker) {
                                changeArtifact(picker, static_cast<size_t>(objects), back);
                            });
                            press(page, IDC_QUEST_EDIT_BUTTON);
                            press(quest, IDOK);
                        });
                    }
                    press(front, IDC_EDIT_QUEST_BUTTON);
                    if (front.find(IDC_EDIT_REWARD_BUTTON)) {
                        script.then(confirm);
                        press(front, IDC_EDIT_REWARD_BUTTON);
                    }
                    press(front, IDOK);
                });
                check(different, name + ": the " + nameOf(map, ref) + " is changed");
                ++objects;
            }
            return objects;
        };
        const i32 objects = pass(false);
        const std::string other = unpackedBytes(map);
        const i32 expected = objects * (hasDeadlines ? 4 : 1);
        check(other.size() == saved.size(), name + " keeps its size");
        const i32 different = differentBytes(saved, other);
        if (different != expected)
            fail("%s: %d bytes changed and not %d", name.c_str(), different, expected);
        pass(true);
        checkSame(saved, unpackedBytes(map), name + " changed back");
        changed += objects;
        withoutQuest += static_cast<i32>(questLocationsOf(map).size()) - objects;
    });
    std::printf("%6d objects changed and changed back, %d have no quest\n", changed, withoutQuest);
}

// --- Captions and pictures ---------------------------------------------------------

// Lists every text of the dialogs that does not fit, for all objects.
void captions()
{
    const std::unique_ptr<WindowPainter> window = openHiddenWindow("Dialogs", { 1100, 820 });
    Player script(window.get());
    Desktop desktop(script, kMapEditorResources);
    std::set<std::string> found;
    i32 looks = 0;
    Walk walk(script, [&](Dialog& front, bool) {
        ++looks;
        for (const Misfit& misfit : misfits(front))
            found.insert(std::to_string(misfit.control->parent() ? misfit.control->parent()->id() : 0) + " "
                         + std::to_string(misfit.control->id()) + ": \"" + misfit.text.bytes() + "\" needs "
                         + std::to_string(misfit.needed) + " and has " + std::to_string(misfit.room));
    });
    forEachMap([&](const std::string&, TGameMap& map) {
        for (const TMapObjectRef& ref : questLocationsOf(map))
            edit(map, ref, script, std::ref(walk));
    });
    for (const std::string& misfit : found)
        fail("dialog %s", misfit.c_str());
    std::printf("%6d looks at dialogs and pages\n", looks);
}

// Writes a picture of the dialogs of an object with each length of a
// description, with and without texts of its own, a deadline or a quest, and of
// each page of the two editors.
void pictures(const std::string& folder)
{
    const std::unique_ptr<WindowPainter> window = openHiddenWindow("Dialogs", { 1100, 820 });
    Player script(window.get());
    Desktop desktop(script, kMapEditorResources);
    std::set<std::string> taken;
    std::string where;
    const Walk::Look take = [&](Dialog& front, bool own) {
        std::string name = std::string(kMapEditorResources.dialog(front.id()).name.bytes());
        if (front.find(IDC_QUEST_EDIT)) {
            const std::string text = front.control(IDC_QUEST_EDIT).text().bytes();
            i32 lines = 1;
            for (const char character : text)
                lines += character == '\n';
            const auto& messages = front.get<TabStrip>(IDC_MESSAGE_TAB);
            name += !messages.isUsable() ? "_none" : "_lines" + std::to_string(lines);
            if (front.get<Button>(IDC_CUSTOMIZE_MESSAGE_CHECK).check())
                name += "_text" + std::to_string(messages.selected());
            if (front.get<Button>(IDC_DEADLINE_CHECK).check())
                name += "_deadline";
        } else if (front.find(IDC_NONE_RADIO)) {
            name += "_" + std::to_string(front.radio(IDC_NONE_RADIO)) + (own ? "" : "_new");
        }
        if (!taken.insert(name).second)
            return;
        // Dear ImGui is done with a new window after a few pictures.
        for (i32 picture = 0; picture < 4; ++picture)
            window->paint(desktop, false);
        check(window->savePicture(utf8::Text::fromBytes(folder + "/" + name + ".png"), &front), name + " is written");
        std::printf("%s: %s\n", name.c_str(), where.c_str());
    };
    Walk walk(script, take);
    // The shipped maps have no deadline.
    const Step setDeadline = [&take](Dialog& front) {
        if (front.control(IDC_DEADLINE_CHECK).isUsable()) {
            press(front, IDC_DEADLINE_CHECK);
            type(front, IDC_MONTH_EDIT, "12");
            type(front, IDC_WEEK_EDIT, "3");
            take(front, true);
        }
        press(front, IDCANCEL);
    };
    forEachMap([&](const std::string& name, TGameMap& map) {
        for (const TMapObjectRef& ref : questLocationsOf(map)) {
            where = name + ", " + nameOf(map, ref);
            edit(map, ref, script, std::ref(walk));
            edit(map, ref, script, setDeadline);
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
            quests_test::unchanged();
        else if (test == "rewritten")
            quests_test::rewritten();
        else if (test == "captions")
            quests_test::captions();
        else if (test == "pictures" && argc > 2)
            quests_test::pictures(argv[2]);
        else if (test == "edits")
            quests_test::edits();
        else
            fail("no test %s", test.c_str());
    });
}
