// Each dialog of the group played through on an object of a shipped map:
// once with Cancel, after which the map must be the same, and once with OK.
#include "dialogs_towns.h"

#include <cstdio>

#include "retailobjecttype.h"
#include "Editor/EditTimedEventSheet.h"
#include "Editor/Generator.h"
#include "Editor/Hero.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/Resources.h"
#include "Editor/Town.h"

using namespace dialogs;
using map_test::check;
using map_test::checkSame;
using map_test::unpackedBytes;

namespace towns_test {
namespace {

bool isUsable(Dialog& dialog, i32 id)
{
    return dialog.control(id).isUsable();
}

std::string textOf(Dialog& dialog, i32 id)
{
    return dialog.control(id).text();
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

// The place of the item with a number.
i32 placeOf(Dialog& dialog, i32 id, intptr_t data)
{
    const auto& items = dialog.get<ItemControl>(id);
    i32 index = 0;
    while (items.itemData(index) != data)
        ++index;
    return index;
}

bool cannotType(Dialog& dialog, i32 id, const std::string& text)
{
    try {
        type(dialog, id, text);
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
            for (const TMapObjectRef& ref : objectsOf(*m_map))
                if (wanted(*m_map, *m_map->getPObject(ref))) {
                    m_ref = ref;
                    return;
                }
        }
        throw std::runtime_error("no shipped map has " + name);
    }

    TGameMap& map() { return *m_map; }
    template <class T>
    const T& object() const
    {
        const TGameMap& map = *m_map;
        return dynamic_cast<const T&>(*map.getPObject(m_ref));
    }

    template <class T>
    T& ownObject()
    {
        return dynamic_cast<T&>(*m_map->getPLayer(m_ref.getBSecondLayer())->getPObject(m_ref.getObjectID()));
    }

    // Another program can put a value into a map that the dialog does not
    // offer. The step looks at it, and OK keeps it.
    void keep(const Step& step)
    {
        const std::string before = unpackedBytes(*m_map);
        check(!confirm([&step](Dialog& front) {
                  step(front);
                  press(front, IDOK);
              }),
              m_name + ": OK keeps a foreign value");
        checkSame(before, unpackedBytes(*m_map), m_name + " with a foreign value");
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

    // The step closes the dialog.
    bool confirm(const Step& step) { return edit(*m_map, m_ref, m_script, step); }

private:
    Script& m_script;
    std::string m_name;
    std::auto_ptr<TGameMap> m_map;
    TMapObjectRef m_ref;
};

template <class T>
Subject::Wanted any()
{
    return [](const TGameMap&, const TGameObject& object) { return dynamic_cast<const T*>(&object) != nullptr; };
}

template <class T>
Subject::Wanted anyWith(std::function<bool(const TGameMap& map, const T& object)> wanted)
{
    return [wanted](const TGameMap& map, const TGameObject& object) {
        const auto* found = dynamic_cast<const T*>(&object);
        return found && wanted(map, *found);
    };
}

// --- Small objects --------------------------------------------------------------

void flaggable(Script& script)
{
    Subject mine(script, "a mine", anyWith<TMine>([](const TGameMap&, const TMine& object) {
        return object.getType() == MINE && object.getOwner() == ePlayerNone;
    }));
    mine.change([](Dialog& front) {
        check(isChecked(front, IDC_NONE_RADIO), "the mine has no owner");
        press(front, IDC_OWNER_PLAYER3_RADIO);
    });
    check(mine.object<TMine>().getOwner() == TPlayer(2), "the mine is the third player's");
    mine.confirm([](Dialog& front) {
        press(front, IDC_OWNER_PLAYER8_RADIO);
        front.get<Button>(IDC_OWNER_PLAYER8_RADIO).doubleClick();
    });
    check(mine.object<TMine>().getOwner() == TPlayer(7), "a double click on a player is OK");
}

void grail(Script& script)
{
    Subject grail(script, "a grail", any<THolyGrail>());
    grail.change([](Dialog& front) {
        type(front, IDC_RADIUS_EDIT, "200");
        leave(front);
        check(textOf(front, IDC_RADIUS_EDIT) == "127", "the radius is at most 127");
        type(front, IDC_RADIUS_EDIT, "55");
        step(front, IDC_RADIUS_SPIN, 1);
        check(cannotType(front, IDC_RADIUS_EDIT, "1000"), "a radius has three digits");
    });
    check(grail.object<THolyGrail>().getRadius() == 56, "the grail's radius");
    grail.confirm([](Dialog& front) {
        type(front, IDC_RADIUS_EDIT, "");
        front.pressKey({ Key::Enter });
    });
    check(grail.object<THolyGrail>().getRadius() == 0, "no number is 0");
}

void sign(Script& script)
{
    Subject sign(script, "a sign", anyWith<TSign>([](const TGameMap&, const TSign& object) {
        return object.getText().find('\n') != std::string::npos;
    }));
    sign.change([](Dialog& front) {
        check(textOf(front, IDC_SIGN_MESSAGE_EDIT).find("\r\n") != std::string::npos, "the edit ends lines its own way");
        check(cannotType(front, IDC_SIGN_MESSAGE_EDIT, std::string(151, 'x')), "a sign has 150 letters");
        type(front, IDC_SIGN_MESSAGE_EDIT, "Beware!\r\n\r\nDragons");
    });
    check(sign.object<TSign>().getText() == "Beware!\n\nDragons", "the sign's message");
}

void witchHut(Script& script)
{
    Subject hut(script, "a witch hut", anyWith<TWitchHut>([](const TGameMap& map, const TWitchHut&) {
        return map.getVersion() >= GAME_VERSION_AB;
    }));
    hut.change([](Dialog& front) {
        auto& skills = front.get<CheckList>(IDC_POTENTIAL_SKILLS_LIST);
        check(skills.count() == kNumSecSkills, "all skills are listed");
        for (i32 index = 0; index < skills.count(); ++index)
            if (skills.check(index))
                toggle(front, IDC_POTENTIAL_SKILLS_LIST, index);
        check(skills.check(0) == 1, "the first skill comes after the last");
    });
    const std::bitset<kNumSecSkills>& skills = hut.object<TWitchHut>().getPotentialSkills();
    check(skills.count() == 1 && skills[eSecSkillSchoolOfAirMagic], "the hut teaches the first skill of the alphabet");

    Subject old(script, "a witch hut of the first game", anyWith<TWitchHut>([](const TGameMap& map, const TWitchHut&) {
        return map.getVersion() == GAME_VERSION_ROE;
    }));
    check(!old.confirm([](Dialog& front) {
              toggle(front, IDC_POTENTIAL_SKILLS_LIST, 3);
              press(front, IDOK);
          }),
          "a hut of the first game cannot be changed");
}

void shrine(Script& script)
{
    Subject shrine(script, "a shrine", anyWith<TShrine>([](const TGameMap&, const TShrine& object) {
        return object.getSpell() == eSpellNone && object.getSpellLevel() == 2;
    }));
    intptr_t spell = 0;
    shrine.change([&spell](Dialog& front) {
        check(textOf(front, IDC_SPELL_STATIC).find('2') != std::string::npos, "the level is in the frame's caption");
        check(!isUsable(front, IDC_SPELL_LIST), "a random spell has no list");
        press(front, IDC_CUSTOM_SPELL_RADIO);
        check(front.get<List>(IDC_SPELL_LIST).selected() == 0, "the first spell is offered");
        choose(front, IDC_SPELL_LIST, 4);
        spell = chosen(front, IDC_SPELL_LIST);
    });
    check(shrine.object<TShrine>().getSpell() == spell && akSpellTraits[spell].m_level == 2, "the shrine's spell");
    shrine.confirm([](Dialog& front) {
        choose(front, IDC_SPELL_LIST, 0);
        front.get<List>(IDC_SPELL_LIST).doubleClick();
    });
    check(shrine.object<TShrine>().getSpell() != spell, "a double click on a spell is OK");
    shrine.change([](Dialog& front) {
        press(front, IDC_RANDOM_SPELL_RADIO);
        check(front.get<List>(IDC_SPELL_LIST).selected() == -1, "no spell is chosen");
    });
    check(shrine.object<TShrine>().getSpell() == eSpellNone, "the spell is random again");
    // Of the first level.
    shrine.ownObject<TShrine>().setSpell(eSpellMagicBolt);
    shrine.keep([](Dialog& front) { check(front.get<List>(IDC_SPELL_LIST).selected() == -1, "the spell is not in the list"); });
}

void garrison(Script& script)
{
    Subject garrison(script, "a garrison", anyWith<TGarrison>([](const TGameMap& map, const TGarrison&) {
        return map.getVersion() >= GAME_VERSION_AB;
    }));
    const bool removable = garrison.object<TGarrison>().getBRemovableUnits();
    intptr_t creature = 0;
    garrison.change([&creature](Dialog& front) {
        press(front, IDC_OWNER_PLAYER2_RADIO);
        press(front, IDC_REMOVABLE_CHECK);
        Dialog& army = panel(front, IDD_ARMY);
        choose(army, IDC_TYPE_COMBO7, 5);
        creature = chosen(army, IDC_TYPE_COMBO7);
        type(army, IDC_QTY_EDIT7, "250");
    });
    const TGarrison& object = garrison.object<TGarrison>();
    check(object.getOwner() == TPlayer(1) && object.getBRemovableUnits() != removable, "the garrison's owner and troops");
    check(object.getArmy()[6].getCreatureType() == creature && object.getArmy()[6].getQuantity() == 250,
          "the garrison's last stack");

    Subject old(script, "a garrison of the first game", anyWith<TGarrison>([](const TGameMap& map, const TGarrison&) {
        return map.getVersion() == GAME_VERSION_ROE;
    }));
    old.confirm([](Dialog& front) {
        check(!isUsable(front, IDC_REMOVABLE_CHECK), "the first game has only removable troops");
        press(front, IDCANCEL);
    });
}

void abandonedMine(Script& script)
{
    Subject mine(script, "an abandoned mine", any<TAbandonedMine>());
    mine.change([](Dialog& front) {
        for (const i32 id : { IDC_RES3_CHECK, IDC_RES4_CHECK, IDC_RES5_CHECK, IDC_RES6_CHECK, IDC_RES2_CHECK, IDC_RES7_CHECK })
            if (isChecked(front, id))
                press(front, id);
        check(isChecked(front, IDC_RES2_CHECK), "mercury comes after gold");
    });
    const TAbandonedMine& object = mine.object<TAbandonedMine>();
    check(object.getNumPotentialResources() == 1 && object.getBIsPotentialResource(eResourceMercury),
          "the mine yields mercury");
}

void scholar(Script& script)
{
    Subject scholar(script, "a scholar", anyWith<TScholar>([](const TGameMap&, const TScholar& object) {
        return object.getRewardType() == TScholar::eRewardRandom;
    }));
    const struct {
        i32 radio;
        i32 combo;
        TScholar::TRewardType type;
    } kinds[] = {
        { IDC_PRI_SKILL_REWARD_RADIO, IDC_PRI_SKILL_REWARD_COMBO, TScholar::eRewardPrimarySkill },
        { IDC_SEC_SKILL_REWARD_RADIO, IDC_SEC_SKILL_REWARD_COMBO, TScholar::eRewardSecondarySkill },
        { IDC_SPELL_REWARD_RADIO, IDC_SPELL_REWARD_COMBO, TScholar::eRewardSpell },
    };
    for (const auto& kind : kinds) {
        intptr_t reward = 0;
        scholar.change([&](Dialog& front) {
            press(front, kind.radio);
            for (const auto& other : kinds)
                check(isUsable(front, other.combo) == (other.combo == kind.combo), "one list can be used");
            choose(front, kind.combo, 2);
            reward = chosen(front, kind.combo);
        });
        const TScholar& object = scholar.object<TScholar>();
        const i32 got = kind.type == TScholar::eRewardPrimarySkill     ? i32(object.getPrimarySkill())
                        : kind.type == TScholar::eRewardSecondarySkill ? i32(object.getSecondarySkill())
                                                                       : i32(object.getSpell());
        check(object.getRewardType() == kind.type && got == reward, "the scholar's reward");
    }
    scholar.change([](Dialog& front) { press(front, IDC_RANDOM_REWARD_RADIO); });
    check(scholar.object<TScholar>().getRewardType() == TScholar::eRewardRandom, "the reward is random again");
    scholar.ownObject<TScholar>().setRewardType(TScholar::eRewardSpell);
    scholar.ownObject<TScholar>().setSpell(eSpellTitansLightningBolt);
    scholar.keep([](Dialog& front) {
        check(front.get<Combo>(IDC_SPELL_REWARD_COMBO).selected() == -1, "the spell is not in the scholar's list");
    });
}

// --- Random dwellings -------------------------------------------------------------

i32 randomTowns(const TGameMap& map)
{
    i32 count = 0;
    for (const TMapObjectRef& ref : objectsOf(map))
        count += map.getPObject(ref)->getType() == RANDOM_TOWN;
    return count;
}

void randomDwelling(Script& script)
{
    Subject dwelling(script, "a random dwelling", anyWith<TRandomGenerator>([](const TGameMap& map, const TRandomGenerator& object) {
        return object.getTownLinkID() == TLinkableObject::s_kNoLinkID && randomTowns(map) > 1;
    }));
    const auto object = [&dwelling]() -> const TRandomGenerator& { return dwelling.object<TRandomGenerator>(); };
    dwelling.change([](Dialog& front) {
        choose(panel(front, IDD_RANDOM_GENERATOR_OWNER), IDC_OWNER_COMBO, 4);
        Dialog& level = panel(front, IDD_RANDOM_GENERATOR_LEVEL);
        type(level, IDC_MAX_LEVEL_EDIT, "9");
        leave(level);
        check(textOf(level, IDC_MAX_LEVEL_EDIT) == "7", "the highest level is 7");
        type(level, IDC_MAX_LEVEL_EDIT, "5");
        type(level, IDC_MIN_LEVEL_EDIT, "6");
        leave(level);
        check(textOf(level, IDC_MIN_LEVEL_EDIT) == "5", "the lowest is not above the highest");
        step(level, IDC_MAX_LEVEL_SPIN, -1);
        check(textOf(level, IDC_MAX_LEVEL_EDIT) == "5", "nor the highest below the lowest");
        type(level, IDC_MIN_LEVEL_EDIT, "0");
        leave(level);
        check(textOf(level, IDC_MIN_LEVEL_EDIT) == "1", "the first level is 1");
        step(level, IDC_MIN_LEVEL_SPIN, 1);

        Dialog& alignment = panel(front, IDD_RANDOM_GENERATOR_ALIGNMENT);
        for (const i32 id : { IDC_ALIGNMENT_CASTLE_CHECK, IDC_ALIGNMENT_RAMPART_CHECK, IDC_ALIGNMENT_TOWER_CHECK,
                              IDC_ALIGNMENT_INFERNO_CHECK, IDC_ALIGNMENT_NECROPOLIS_CHECK, IDC_ALIGNMENT_DUNGEON_CHECK,
                              IDC_ALIGNMENT_STRONGHOLD_CHECK, IDC_ALIGNMENT_FORTRESS_CHECK, IDC_ALIGNMENT_CONFLUX_CHECK })
            if (isChecked(alignment, id))
                press(alignment, id);
        check(isChecked(alignment, IDC_ALIGNMENT_CASTLE_CHECK), "the castle comes after the last town");
    });
    check(object().getOwner() == TPlayer(3) && object().getMinLevel() == 1 && object().getMaxLevel() == 4,
          "the dwelling's owner and levels");
    check(object().getAlignments().count() == 1 && object().getAlignments()[eTownCastle], "the dwelling's town");

    const auto linkTo = [&dwelling, &object](i32 index) {
        std::string town;
        dwelling.change([&town, index](Dialog& front) {
            Dialog& alignment = panel(front, IDD_RANDOM_GENERATOR_ALIGNMENT);
            press(alignment, IDC_SAME_AS_TOWN_RADIO);
            check(!isUsable(alignment, IDC_ALIGNMENT_TOWER_CHECK) && isChecked(alignment, IDC_ALIGNMENT_TOWER_CHECK),
                  "a dwelling like a town can be of any");
            choose(alignment, IDC_TOWN_LIST, index);
            town = alignment.get<List>(IDC_TOWN_LIST).itemText(index);
        });
        const TGameMap& map = dwelling.map();
        const TMapObjectRef ref = map.getLinkableObjectRef(object().getTownLinkID());
        const TTilePoint place = map.getObjectLoc(ref) - map.getPObject(ref)->getTriggerLoc();
        check(town.find("(" + std::to_string(place.x()) + ", " + std::to_string(place.y())) != std::string::npos,
              "the dwelling is linked to " + town);
        check(object().getAlignments().all(), "and may be of any town");
    };
    linkTo(1);
    linkTo(0);
    dwelling.change([](Dialog& front) {
        Dialog& alignment = panel(front, IDD_RANDOM_GENERATOR_ALIGNMENT);
        check(alignment.get<List>(IDC_TOWN_LIST).selected() == 0, "the town is shown");
        press(alignment, IDC_ANY_ALIGNMENT_RADIO);
        check(!isUsable(alignment, IDC_TOWN_LIST), "the towns cannot be chosen");
        press(alignment, IDC_ALIGNMENT_CONFLUX_CHECK);
    });
    check(object().getTownLinkID() == TLinkableObject::s_kNoLinkID && object().getAlignments().count() == kNumTownTypes - 1,
          "the dwelling is linked to no town");
}

void otherDwellings(Script& script)
{
    Subject aligned(script, "a random dwelling of one level", any<TRandomlyAlignedGenerator>());
    aligned.change([](Dialog& front) { choose(panel(front, IDD_RANDOM_GENERATOR_OWNER), IDC_OWNER_COMBO, 8); });
    check(aligned.object<TRandomlyAlignedGenerator>().getOwner() == TPlayer(7), "the dwelling's owner");

    Subject leveled(script, "a random dwelling of one town", any<TRandomlyLeveledGenerator>());
    leveled.change([](Dialog& front) {
        choose(panel(front, IDD_RANDOM_GENERATOR_OWNER), IDC_OWNER_COMBO, 1);
        Dialog& level = panel(front, IDD_RANDOM_GENERATOR_LEVEL);
        type(level, IDC_MIN_LEVEL_EDIT, "1");
        type(level, IDC_MAX_LEVEL_EDIT, "2");
    });
    const auto& object = leveled.object<TRandomlyLeveledGenerator>();
    check(object.getOwner() == TPlayer(0) && object.getMinLevel() == 0 && object.getMaxLevel() == 1,
          "the dwelling's owner and levels");
}

// --- Towns --------------------------------------------------------------------------

enum { kGeneral, kGarrison, kBuildings, kSpells, kTimedEvents };

void townName(Script& script)
{
    Subject town(script, "a town without a name of its own", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        return !object.getBCustomName() && object.getName().empty() && map.getVersion() == GAME_VERSION_ROE;
    }));
    town.change([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        check(textOf(page, IDC_NAME_EDIT) == kUnknownStr && !isUsable(page, IDC_NAME_EDIT), "the name is unknown");
        press(page, IDC_CUSTOMIZE_CHECK);
        check(textOf(page, IDC_NAME_EDIT).empty() && page.get<Edit>(IDC_NAME_EDIT).hasFocus(), "it can be typed");
        check(!isUsable(front, IDOK), "a town needs a name");
        press(page, IDC_CUSTOMIZE_CHECK);
        check(isUsable(front, IDOK) && textOf(page, IDC_NAME_EDIT) == kUnknownStr, "or none of its own");
        press(page, IDC_CUSTOMIZE_CHECK);
        check(!isUsable(front, IDOK), "but not a blank one");
        type(page, IDC_NAME_EDIT, "  ");
        check(!isUsable(front, IDOK), "nor of spaces");
        check(cannotType(page, IDC_NAME_EDIT, "Thirteen Town"), "the first game has 12 letters");
        type(page, IDC_NAME_EDIT, "Twelve Towns");
        check(isUsable(front, IDOK), "a name will do");
    });
    check(town.object<TTown>().getBCustomName() && town.object<TTown>().getName() == "Twelve Towns", "the town's name");
    town.change([](Dialog& front) { press(turnTo(front, kGeneral), IDC_CUSTOMIZE_CHECK); });
    check(!town.object<TTown>().getBCustomName(), "the town has no name of its own again");
    town.change([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        press(page, IDC_CUSTOMIZE_CHECK);
        check(textOf(page, IDC_NAME_EDIT) == "Twelve Towns" && isUsable(front, IDOK), "the old name comes back");
    });
}

void townHero(Script& script)
{
    Subject town(script, "a town that a hero can visit", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        return object.getOwner() != ePlayerNone && object.getPVisitingHero() == nullptr
            && map.getAvailableHeroOwnersMask()[object.getOwner()] && !map.getPlayers()[object.getOwner()].getBGenerateHero()
            && object.getTownType() < kNumTownTypes;
    }));
    const auto add = [&script](Page& page, i32 heroClass) {
        script.then([heroClass](Dialog& front) {
            check(front.id() == IDD_SELECT_HERO_CLASS, "the classes are offered");
            choose(front, IDC_HERO_CLASS_LIST, heroClass);
            press(front, IDOK);
        });
        press(page, IDC_ADD_HERO_BUTTON);
    };
    town.change([&](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        check(!isUsable(page, IDC_EDIT_HERO_BUTTON) && !isUsable(page, IDC_REMOVE_HERO_BUTTON), "no hero visits");
        script.then([](Dialog& classes) { press(classes, IDCANCEL); });
        press(page, IDC_ADD_HERO_BUTTON);
        check(textOf(page, IDC_VISITING_HERO_CLASS_STATIC).empty(), "no class, no hero");
        add(page, 0);
        check(!textOf(page, IDC_VISITING_HERO_NAME_STATIC).empty() && !isUsable(page, IDC_ADD_HERO_BUTTON), "a hero visits");
        press(page, IDC_REMOVE_HERO_BUTTON);
        check(textOf(page, IDC_VISITING_HERO_NAME_STATIC).empty() && isUsable(page, IDC_ADD_HERO_BUTTON), "and is gone");
        add(page, 2);
        // The hero's own sheet, over the copy of the map in the town's.
        script.then([](Dialog& hero) {
            for (i32 index = 0; index < pageCount(hero); ++index)
                turnTo(hero, index);
            Page& general = turnTo(hero, 0);
            press(general, IDC_CUSTOMIZE_NAME_CHECK);
            type(general, IDC_NAME_EDIT, "Gem Again");
            press(hero, IDOK);
        });
        press(page, IDC_EDIT_HERO_BUTTON);
        check(textOf(page, IDC_VISITING_HERO_NAME_STATIC) == "Gem Again", "the hero has another name");
        // The other pages, once the hero has replaced the copy.
        for (i32 index = 1; index < pageCount(front); ++index)
            turnTo(front, index);
        check(textOf(turnTo(front, kGeneral), IDC_VISITING_HERO_NAME_STATIC) == "Gem Again", "which stays");
    });
    const THero* hero = town.object<TTown>().getPVisitingHero();
    check(hero && hero->getName() == "Gem Again" && hero->getOwner() == town.object<TTown>().getOwner(),
          "the hero is in the town");

    // A town without an owner has no hero.
    const TPlayer owner = town.object<TTown>().getOwner();
    town.change([&](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        script.then([](Dialog& question) { press(question, IDNO); });
        choose(page, IDC_PLAYER_COMBO, 0);
        check(chosen(page, IDC_PLAYER_COMBO) == owner, "No keeps the owner");
        script.then([](Dialog& question) { press(question, IDYES); });
        choose(page, IDC_PLAYER_COMBO, 0);
        check(textOf(page, IDC_VISITING_HERO_NAME_STATIC).empty() && !isUsable(page, IDC_ADD_HERO_BUTTON),
              "Yes sends the hero away");
    });
    check(town.object<TTown>().getOwner() == ePlayerNone && !town.object<TTown>().getPVisitingHero(),
          "the town is nobody's");
    town.change([owner](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        choose(page, IDC_PLAYER_COMBO, placeOf(page, IDC_PLAYER_COMBO, owner));
        check(isUsable(page, IDC_ADD_HERO_BUTTON), "a hero can come again");
    });
    check(town.object<TTown>().getOwner() == owner, "the town has its owner back");

    // A random hero has a sheet of another kind.
    town.change([&](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        script.then([](Dialog& classes) {
            choose(classes, IDC_HERO_CLASS_LIST, classes.get<List>(IDC_HERO_CLASS_LIST).count() - 1);
            press(classes, IDOK);
        });
        press(page, IDC_ADD_HERO_BUTTON);
        check(textOf(page, IDC_VISITING_HERO_CLASS_STATIC) == kRandomStr, "a random hero visits");
        script.then([](Dialog& hero) { press(hero, IDOK); });
        press(page, IDC_EDIT_HERO_BUTTON);
        check(textOf(page, IDC_VISITING_HERO_NAME_STATIC) == kUnknownStr, "whose name is unknown");
    });
}

// What the original undoes when a town changes its owner.
void townOwner(Script& script)
{
    Subject main(script, "a main town with a hero", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        const TPlayer owner = object.getOwner();
        if (owner == ePlayerNone || object.getType() != TOWN || !map.getPlayers()[owner].getBGenerateHero()
            || !map.getPlayers()[owner].getBHasMainTown())
            return false;
        const TMapObjectRef ref = map.getPlayers()[owner].getMainTownRef();
        return map.getPObject(ref) == &object && map.getAvailableHeroOwnersMask().all();
    }));
    const TPlayer owner = main.object<TTown>().getOwner();
    const auto other = [owner](Page& page) { return placeOf(page, IDC_PLAYER_COMBO, owner == 0 ? 1 : 0); };
    check(!main.confirm([&](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        choose(page, IDC_PLAYER_COMBO, other(page));
        choose(page, IDC_PLAYER_COMBO, placeOf(page, IDC_PLAYER_COMBO, owner));
        press(front, IDOK);
    }), "the old owner again is no change");
    check(main.map().getPlayers()[owner].getBHasMainTown(), "and the owner keeps the main town");
    main.change([&](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        choose(page, IDC_PLAYER_COMBO, other(page));
        check(!isUsable(page, IDC_ADD_HERO_BUTTON), "the page still takes the town for the main one");
        choose(page, IDC_PLAYER_COMBO, placeOf(page, IDC_PLAYER_COMBO, owner));
        press(turnTo(front, kGarrison), IDC_GROUPED_RADIO);
    });
    check(main.map().getPlayers()[owner].getBHasMainTown() == map_test::kFixesBugs,
          "with another change the original loses the main town");
    main.confirm([](Dialog& front) {
        check(isUsable(turnTo(front, kGeneral), IDC_ADD_HERO_BUTTON) != map_test::kFixesBugs, "and a hero can visit it");
        press(front, IDCANCEL);
    });

    const auto linked = [](const TGameMap& map, const TTown& town) {
        i32 count = 0;
        for (const TMapObjectRef& ref : objectsOf(map)) {
            const auto* dwelling = dynamic_cast<const TAbstractRandomlyAlignedGenerator*>(map.getPObject(ref));
            count += dwelling && dwelling->getTownLinkID() == town.getLinkID();
        }
        return count;
    };
    Subject random(script, "a random town with dwellings", anyWith<TTown>([&linked](const TGameMap& map, const TTown& object) {
        return object.getType() == RANDOM_TOWN && object.getOwner() == TPlayer(0) && linked(map, object) > 0;
    }));
    const i32 dwellings = linked(random.map(), random.object<TTown>());
    random.change([](Dialog& front) { choose(turnTo(front, kGeneral), IDC_PLAYER_COMBO, 0); });
    check(linked(random.map(), random.object<TTown>()) == (map_test::kFixesBugs ? dwellings : 0),
          "in the original a new owner unlinks the dwellings of a random town");
}

void townAlignment(Script& script)
{
    Subject town(script, "a random town", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        return object.getType() == RANDOM_TOWN && map.getVersion() == GAME_VERSION_SOD && object.getAlignment() == ePlayerNone;
    }));
    town.change([](Dialog& front) { choose(turnTo(front, kGeneral), IDC_ALIGNMENT_COMBO, 6); });
    check(town.object<TTown>().getAlignment() == TPlayer(5), "the town is like the sixth player's");
    town.ownObject<TTown>().setAlignment(TPlayer(12));
    town.keep([](Dialog& front) {
        check(turnTo(front, kGeneral).get<Combo>(IDC_ALIGNMENT_COMBO).selected() == -1, "there is no thirteenth player");
    });
    Subject old(script, "a random town of the first game", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        return object.getType() == RANDOM_TOWN && map.getVersion() == GAME_VERSION_ROE;
    }));
    old.confirm([](Dialog& front) {
        Page& page = turnTo(front, kGeneral);
        check(page.control(IDC_ALIGNMENT_COMBO).isVisible() && !isUsable(page, IDC_ALIGNMENT_COMBO),
              "the first game has no choice");
        press(front, IDCANCEL);
    });
}

void townGarrison(Script& script)
{
    Subject town(script, "a town without a garrison of its own", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        return !object.getBCustomGarrison() && object.getType() == RANDOM_TOWN && map.getVersion() >= GAME_VERSION_AB;
    }));
    town.change([](Dialog& front) {
        Page& page = turnTo(front, kGarrison);
        Dialog& army = panel(page, IDD_ARMY);
        check(!isUsable(army, IDC_TYPE_COMBO1), "the garrison is the game's");
        press(page, IDC_CUSTOMIZE_CHECK);
        choose(army, IDC_TYPE_COMBO1, 1);
        type(army, IDC_QTY_EDIT1, "77");
        press(page, IDC_CUSTOMIZE_CHECK);
        check(textOf(army, IDC_QTY_EDIT1).empty(), "the troops are out of sight");
        press(page, IDC_CUSTOMIZE_CHECK);
        check(textOf(army, IDC_QTY_EDIT1) == "77", "and back");
        // The random creatures of a random town come last.
        choose(army, IDC_TYPE_COMBO2, army.get<Combo>(IDC_TYPE_COMBO2).count() - 1);
        press(page, IDC_GROUPED_RADIO);
    });
    const TTown& object = town.object<TTown>();
    check(object.getBCustomGarrison() && object.getBGroupedFormation(), "the town's garrison stands together");
    check(object.getGarrison()[0].getQuantity() == 77
              && object.getGarrison()[1].getCreatureType() == akRandomCreatureTraits[kNumRandomCreatureTypes - 1].m_creatureType,
          "the town's troops");
}

void townBuildings(Script& script)
{
    Subject town(script, "a castle with a fort", anyWith<TTown>([](const TGameMap&, const TTown& object) {
        return !object.getBCustomBuildings() && object.getTownType() == eTownCastle
            && object.getBuildingStates()[eBuildingFort].getBBuilt();
    }));
    const auto states = [&town](TBuilding building) { return town.object<TTown>().getBuildingStates()[building]; };
    const auto item = [](Tree& tree, i32 building) {
        const std::function<Tree::Item*(Tree::Item*)> find = [&](Tree::Item* parent) -> Tree::Item* {
            for (Tree::Item* child = tree.firstChild(parent); child; child = tree.nextSibling(child)) {
                Tree::Item* found = (child->data & 0xffff) == building ? child : find(child);
                if (found)
                    return found;
            }
            return nullptr;
        };
        return find(nullptr);
    };
    town.change([](Dialog& front) {
        Page& page = turnTo(front, kBuildings);
        check(isChecked(page, IDC_HAS_FORT_CHECK) && !isUsable(page, IDC_BUILDING_TREE), "the town has a fort");
        press(page, IDC_HAS_FORT_CHECK);
    });
    check(!states(eBuildingFort).getBBuilt(), "the fort is gone");

    town.change([&item](Dialog& front) {
        Page& page = turnTo(front, kBuildings);
        press(page, IDC_CUSTOMIZE_CHECK);
        check(!isUsable(page, IDC_HAS_FORT_CHECK) && isUsable(page, IDC_BUILDING_TREE), "the tree is there to change");
        auto& tree = page.get<Tree>(IDC_BUILDING_TREE);
        press(page, IDC_DEMOLISH_ALL_BUTTON);
        tree.select(item(tree, eBuildingCastle));
        check(!textOf(page, IDC_BUILDING_DESCRIPTION_STATIC).empty(), "the castle is described");
        press(page, IDC_BUILT_CHECK);
        check(item(tree, eBuildingFort)->bold && item(tree, eBuildingCitadel)->bold, "a castle needs a fort and a citadel");
        tree.select(item(tree, eBuildingCitadel));
        press(page, IDC_ENABLED_CHECK);
        check(!isChecked(page, IDC_BUILT_CHECK) && !isUsable(page, IDC_BUILT_CHECK), "a disabled building is not built");
        tree.select(item(tree, eBuildingCastle));
        check(!isUsable(page, IDC_BUILT_CHECK) && isChecked(page, IDC_ENABLED_CHECK), "nor what needs it");
        tree.select(item(tree, eBuildingTavern));
        press(page, IDC_BUILT_CHECK);
    });
    check(town.object<TTown>().getBCustomBuildings(), "the town has its own buildings");
    check(states(eBuildingFort).getBBuilt() && !states(eBuildingCitadel).getBBuilt() && states(eBuildingCitadel).getBDisabled()
              && !states(eBuildingCastle).getBBuilt() && !states(eBuildingCastle).getBDisabled()
              && states(eBuildingTavern).getBBuilt() && !states(eBuildingTownHall).getBBuilt(),
          "the town's buildings");

    town.change([&item](Dialog& front) {
        Page& page = turnTo(front, kBuildings);
        auto& tree = page.get<Tree>(IDC_BUILDING_TREE);
        tree.select(item(tree, eBuildingCitadel));
        check(!isChecked(page, IDC_ENABLED_CHECK), "the citadel is still disabled");
        press(page, IDC_ENABLED_CHECK);
        check(isUsable(page, IDC_BUILT_CHECK), "it can be built again");
        press(page, IDC_ENABLED_CHECK);
        press(page, IDC_BUILD_ALL_BUTTON);
        check(isChecked(page, IDC_BUILT_CHECK) && isChecked(page, IDC_ENABLED_CHECK), "all is built, what was disabled too");
    });
    i32 built = 0;
    for (i32 building = 0; building < kNumBuildings; ++building) {
        const bool exists = !town.object<TTown>().getTownTypeTraits().m_akBuildingTraits[building].isDisallowed();
        check(states(TBuilding(building)).getBBuilt() == exists && !states(TBuilding(building)).getBDisabled(),
              "building " + std::to_string(building) + " is built if a castle has it");
        built += exists;
    }
    check(built > 30, "a castle has many buildings");

    town.change([](Dialog& front) {
        Page& page = turnTo(front, kBuildings);
        press(page, IDC_CUSTOMIZE_CHECK);
        check(isChecked(page, IDC_HAS_FORT_CHECK) && !isUsable(page, IDC_BUILDING_TREE), "only the fort is left to choose");
        check(!page.get<Tree>(IDC_BUILDING_TREE).firstChild(nullptr)->bold, "the tree is empty");
    });
    check(!town.object<TTown>().getBCustomBuildings() && states(eBuildingFort).getBBuilt()
              && !states(eBuildingCitadel).getBBuilt(),
          "the town has the game's buildings again");
}

void townSpells(Script& script)
{
    Subject town(script, "a tower", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        return map.getVersion() >= GAME_VERSION_AB && object.getTownType() == eTownTower
            && object.getObligatorySpellsMask().none() && object.getDisabledSpellsMask().none();
    }));
    std::vector<intptr_t> wanted;
    intptr_t unwanted = 0;
    town.change([&](Dialog& front) {
        Page& page = turnTo(front, kSpells);
        check(page.get<Combo>(IDC_SPELL_LEVEL_COMBO).count() == 5, "a tower's guild has five levels");
        choose(page, IDC_SPELL_LEVEL_COMBO, 4);
        auto& must = page.get<CheckList>(IDC_OBLIGATORY_SPELLS_LIST);
        toggle(page, IDC_OBLIGATORY_SPELLS_LIST, 1);
        check(!must.isItemEnabled(0) && must.isItemEnabled(1), "the last level has room for one spell");
        toggle(page, IDC_OBLIGATORY_SPELLS_LIST, 0);
        check(must.check(0) == 0, "a second one cannot be chosen");
        toggle(page, IDC_OBLIGATORY_SPELLS_LIST, 1);
        check(must.isItemEnabled(0), "until the first is gone");
        toggle(page, IDC_OBLIGATORY_SPELLS_LIST, 0);
        wanted = { must.itemData(0) };
        choose(page, IDC_SPELL_LEVEL_COMBO, 0);
        for (i32 index = 0; index < 5; ++index) {
            toggle(page, IDC_OBLIGATORY_SPELLS_LIST, index);
            wanted.push_back(must.itemData(index));
        }
        check(!must.isItemEnabled(5), "the first level has room for five");
        auto& may = page.get<CheckList>(IDC_DISABLED_SPELLS_LIST);
        i32 index = 6;
        while (!may.isItemEnabled(index))
            ++index;
        toggle(page, IDC_DISABLED_SPELLS_LIST, index);
        unwanted = may.itemData(index);
        choose(page, IDC_SPELL_LEVEL_COMBO, 1);
        choose(page, IDC_SPELL_LEVEL_COMBO, 0);
        check(must.check(4) == 1 && !must.isItemEnabled(5) && may.check(index) == 0, "the level shows it again");
    });
    std::bitset<kNumSpells> obligatory;
    for (const intptr_t spell : wanted)
        obligatory.set(static_cast<size_t>(spell));
    check(town.object<TTown>().getObligatorySpellsMask() == obligatory, "the spells that must appear");
    check(town.object<TTown>().getDisabledSpellsMask() == std::bitset<kNumSpells>().set(static_cast<size_t>(unwanted)),
          "the spell that may not");

    Subject old(script, "a town of the first game", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        return map.getVersion() == GAME_VERSION_ROE && object.getTownType() == eTownFortress;
    }));
    old.confirm([](Dialog& front) {
        Page& page = turnTo(front, kSpells);
        check(page.get<Combo>(IDC_SPELL_LEVEL_COMBO).count() == 3, "a fortress's guild has three levels");
        check(!page.get<CheckList>(IDC_OBLIGATORY_SPELLS_LIST).isItemEnabled(0), "no spell must appear in the first game");
        press(front, IDCANCEL);
    });
}

// --- Timed events ---------------------------------------------------------------------

enum { kEventGeneral, kEventResources, kEventBuildings, kEventCreatures };

void nameEvent(Dialog& sheet, const std::string& name, const std::string& day)
{
    Page& page = turnTo(sheet, kEventGeneral);
    type(page, IDC_EVENT_NAME_EDIT, name);
    type(page, IDC_EVENT_FIRST_OCCURENCE_EDIT, day);
}

void townEvents(Script& script)
{
    Subject town(script, "an inferno without events", anyWith<TTown>([](const TGameMap& map, const TTown& object) {
        return object.getTimedEvents().empty() && object.getTownType() == eTownInferno && map.getVersion() == GAME_VERSION_SOD;
    }));
    const auto add = [&script](Page& page, const std::string& name, const std::string& day) {
        script.then([=](Dialog& front) {
            check(!isUsable(front, IDOK), "a new event has no name");
            nameEvent(front, name, day);
            press(front, IDOK);
        });
        press(page, IDC_EVENTS_ADD_BUTTON);
    };
    const auto listOf = [](Page& page) {
        std::string names;
        const auto& events = page.get<List>(IDC_TOWN_EVENTS_LIST);
        for (i32 index = 0; index < events.count(); ++index)
            names += (index == events.selected() ? "[" : "") + events.itemText(index).substr(events.itemText(index).rfind(' ') + 1)
                + (index == events.selected() ? "] " : " ");
        return names;
    };
    town.change([&](Dialog& front) {
        Page& page = turnTo(front, kTimedEvents);
        check(!isUsable(page, IDC_EVENTS_EDIT_BUTTON) && !isUsable(page, IDC_EVENTS_REMOVE_ALL_BUTTON), "there is no event");
        script.then([](Dialog& event) { press(event, IDCANCEL); });
        press(page, IDC_EVENTS_ADD_BUTTON);
        check(listOf(page).empty(), "Cancel adds none");
        add(page, "Second", "10");
        add(page, "First", "3");
        add(page, "Third", "10");
        check(listOf(page) == "First Second [Third] ", "the events are listed by day");
        check(isUsable(page, IDC_EVENTS_MOVE_UP_BUTTON) && !isUsable(page, IDC_EVENTS_MOVE_DOWN_BUTTON), "the last can go up");
        press(page, IDC_EVENTS_MOVE_UP_BUTTON);
        check(listOf(page) == "First [Third] Second ", "within its day");
        check(!isUsable(page, IDC_EVENTS_MOVE_UP_BUTTON), "but not out of it");
        press(page, IDC_EVENTS_MOVE_DOWN_BUTTON);
        check(listOf(page) == "First Second [Third] ", "and down again");
        script.then([](Dialog& event) {
            nameEvent(event, "Zeroth", "1");
            press(event, IDOK);
        });
        choose(page, IDC_TOWN_EVENTS_LIST, 1);
        page.get<List>(IDC_TOWN_EVENTS_LIST).doubleClick();
        check(listOf(page) == "[Zeroth] First Third ", "a double click opens the event");
        choose(page, IDC_TOWN_EVENTS_LIST, 1);
        front.pressKey({ Key::Delete });
        check(listOf(page) == "Zeroth [Third] ", "Delete removes one");
        press(page, IDC_EVENTS_REMOVE_BUTTON);
        check(listOf(page) == "[Zeroth] ", "the button too");
        press(page, IDC_EVENTS_REMOVE_ALL_BUTTON);
        check(listOf(page).empty() && page.get<Button>(IDC_EVENTS_ADD_BUTTON).hasFocus(), "and the other all of them");
        add(page, "Demons", "8");
        script.then([](Dialog& event) {
            Page& resources = turnTo(event, kEventResources);
            Dialog& quantities = panel(resources, IDD_RESOURCE_QUANTITIES);
            type(quantities, IDC_RESOURCE1_EDIT, "25");
            type(quantities, IDC_RESOURCE7_EDIT, "9999");
            press(quantities, IDC_RESOURCE7_TAKE_RADIO);
            Page& buildings = turnTo(event, kEventBuildings);
            auto& tree = buildings.get<Tree>(IDC_BUILDING_TREE);
            Tree::Item* hall = tree.firstChild(nullptr);
            check((hall->data & 0xffff) == eBuildingTownHall && tree.selected() == hall, "the town hall comes first");
            tree.select(tree.firstChild(tree.firstChild(hall)));
            press(buildings, IDC_BUILD_CHECK);
            check(hall->bold, "a capitol needs a town hall");
            tree.select(tree.firstChild(hall));
            check(isChecked(buildings, IDC_BUILD_CHECK), "and a city hall");
            press(buildings, IDC_BUILD_CHECK);
            check(!tree.firstChild(tree.firstChild(hall))->bold && hall->bold, "without which there is no capitol");
            Page& creatures = turnTo(event, kEventCreatures);
            check(textOf(creatures, IDC_GENERATOR1_STATIC).find("Imp") != std::string::npos, "the creatures are named");
            type(creatures, IDC_QTY_EDIT1, "15");
            type(creatures, IDC_QTY_EDIT7, "2");
            step(creatures, IDC_QTY_SPIN7, -1);
            press(event, IDOK);
        });
        press(page, IDC_EVENTS_EDIT_BUTTON);
    });
    const std::vector<TTown::TTimedEvent>& events = town.object<TTown>().getTimedEvents();
    check(events.size() == 1 && events[0].getName() == "Demons" && events[0].getFirstOccurence() == 7, "the town's event");
    check(events[0].getResourceQuantities().get(eResourceWood) == 25 && events[0].getResourceQuantities().get(eResourceGold) == -9999,
          "what it gives and takes");
    check(events[0].getBuildMask().count() == 1 && events[0].getBuildMask()[eBuildingTownHall], "what it builds");
    check(events[0].getGeneratorBonuses().get(TTown::eGeneratorFirst) == 15
              && events[0].getGeneratorBonuses().get(TTown::eGeneratorLast) == 1,
          "whom it brings");
}

// The sheet of the map's own events, which the map specifications open.
void mapEvent(Script& script)
{
    TPlayerMask players;
    players.set(0).set(3);
    TTimedEvent old;
    old.setName("Rain");
    const Step change = [](Dialog& front) {
        Page& page = turnTo(front, kEventGeneral);
        check(pageCount(front) == 2, "a map's event builds nothing");
        type(page, IDC_EVENT_NAME_EDIT, " ");
        check(!isUsable(front, IDOK), "an event needs a name");
        type(page, IDC_EVENT_NAME_EDIT, "Snow");
        check(isUsable(front, IDOK), "it has one");
        type(page, IDC_MESSAGE_EDIT, "It is\r\ncold.");
        check(!isUsable(page, IDC_EVENT_PLAYER2_CHECK), "the second player is not there");
        press(page, IDC_EVENT_PLAYER4_CHECK);
        check(isChecked(page, IDC_EVENT_HUMAN_CHECK) && !isChecked(page, IDC_EVENT_COMPUTER_CHECK), "it is for people");
        press(page, IDC_EVENT_HUMAN_CHECK);
        check(!isChecked(page, IDC_EVENT_HUMAN_CHECK) && isChecked(page, IDC_EVENT_COMPUTER_CHECK), "or else for computers");
        press(page, IDC_EVENT_COMPUTER_CHECK);
        check(isChecked(page, IDC_EVENT_HUMAN_CHECK) && !isChecked(page, IDC_EVENT_COMPUTER_CHECK), "and back");
        press(page, IDC_EVENT_COMPUTER_CHECK);
        type(page, IDC_EVENT_FIRST_OCCURENCE_EDIT, "999");
        leave(page);
        check(textOf(page, IDC_EVENT_FIRST_OCCURENCE_EDIT) == std::to_string(kNumDaysPerYear * 2), "within two years");
        type(page, IDC_EVENT_FIRST_OCCURENCE_EDIT, "0");
        leave(page);
        check(textOf(page, IDC_EVENT_FIRST_OCCURENCE_EDIT) == "1", "from the first day");
        step(page, IDC_EVENT_FIRST_OCCURENCE_SPIN, 1);
        choose(page, IDC_EVENT_SUBSEQUENT_COMBO, 8);
        Dialog& quantities = panel(turnTo(front, kEventResources), IDD_RESOURCE_QUANTITIES);
        type(quantities, IDC_RESOURCE4_EDIT, "7");
        press(quantities, IDC_RESOURCE4_TAKE_RADIO);
        step(quantities, IDC_RESOURCE5_SPIN, 1);
    };
    script.then(change).then([](Dialog& front) { press(front, IDCANCEL); });
    TEditTimedEventSheet cancelled(players, GAME_VERSION_SOD, old);
    check(cancelled.run() == IDCANCEL && cancelled.getEvent() == old, "Cancel keeps the event");
    script.then(change).then([](Dialog& front) { press(front, IDOK); });
    TEditTimedEventSheet sheet(players, GAME_VERSION_SOD, old);
    check(sheet.run() == IDOK, "OK confirms it");
    const TTimedEvent event = sheet.getEvent();
    check(event.getName() == "Snow" && event.getMessage() == "It is\ncold.", "the event's texts");
    check(event.getBApplyToPlayer(TPlayer(0)) && event.getBApplyToPlayer(TPlayer(1)) && !event.getBApplyToPlayer(TPlayer(3)),
          "its players, the absent ones as they were");
    check(event.getBApplyToHuman() && event.getBApplyToComputer(), "for people and computers");
    check(event.getFirstOccurence() == 1 && event.getSubsequentInterval() == 14, "its days");
    check(event.getResourceQuantities().get(eResourceSulfur) == -7 && event.getResourceQuantities().get(eResourceCrystal) == 1,
          "its resources");

    script.then([](Dialog& front) {
        Page& page = turnTo(front, kEventGeneral);
        check(!isUsable(page, IDC_EVENT_HUMAN_CHECK), "events of the first game are for people");
        check(cannotType(page, IDC_MESSAGE_EDIT, std::string(TTimedEvent::s_kMaxMessageLen + 1, 'x')), "and short");
        press(front, IDCANCEL);
    });
    TEditTimedEventSheet(players, GAME_VERSION_ROE, old).run();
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
        { "flaggable objects", flaggable },
        { "grail", grail },
        { "sign", sign },
        { "witch hut", witchHut },
        { "shrine", shrine },
        { "garrison", garrison },
        { "abandoned mine", abandonedMine },
        { "scholar", scholar },
        { "random dwelling", randomDwelling },
        { "other random dwellings", otherDwellings },
        { "town: name", townName },
        { "town: visiting hero", townHero },
        { "town: owner", townOwner },
        { "town: alignment", townAlignment },
        { "town: garrison", townGarrison },
        { "town: buildings", townBuildings },
        { "town: spells", townSpells },
        { "town: timed events", townEvents },
        { "timed event of a map", mapEvent },
    };
    for (const auto& part : parts) {
        std::printf("%s\n", part.name);
        part.play(script);
    }
}

}
