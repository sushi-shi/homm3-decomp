// The properties of objects and of the map, through the window: for one object
// of each kind in the maps that the game has, a double click and the context
// menu open its dialog, and what OK does there is the same change to the map as
// the model's own setter. dialogs_*.cpp try every field of every dialog.
#include "map_window_test.h"

#include "retailobjecttype.h"
#include "Dialogs/Script.h"
#include "Dialogs/StandardIds.h"
#include "Platform/File.h"
#include "Platform/Folder.h"
#include "Editor/BlackBox.h"
#include "Editor/Event.h"
#include "Editor/GameResource.h"
#include "Editor/Generator.h"
#include "Editor/Hero.h"
#include "Editor/MapFile.h"
#include "Editor/Monster.h"
#include "Editor/ObjectSpecializations.h"
#include "Editor/QuestGuard.h"
#include "Editor/SeersHut.h"
#include "Editor/resource.h"
#include "Editor/Town.h"

#include <optional>

namespace {

using dialogs::Dialog;
using dialogs::press;
using dialogs::turnToPage;
using map_test::check;
using map_test::checkSame;
using map_window::Edit;
using map_window::Session;

struct Kind {
    const char* name;
    std::function<bool(const TGameMap& map, const TGameObject& object)> isOne;
    // What the player does in the dialog before OK, and the same without it.
    std::function<void(Dialog& front)> change;
    std::function<void(TGameObject& object)> model;
};

template <class Object>
Kind kindOf(const char* name, std::function<bool(const TGameMap& map, const Object& object)> isOne,
            std::function<void(Dialog& front)> change, std::function<void(Object& object)> model)
{
    return { name,
             [isOne](const TGameMap& map, const TGameObject& object) {
                 const Object* one = dynamic_cast<const Object*>(&object);
                 return one && isOne(map, *one);
             },
             change, [model](TGameObject& object) { model(dynamic_cast<Object&>(object)); } };
}

void choosePatrol(Dialog& page)
{
    dialogs::choose(page, IDC_PATROL_COMBO, page.get<dialogs::Combo>(IDC_PATROL_COMBO).itemWith(10));
}

void chooseOwner(Dialog& front)
{
    dialogs::choose(front.get<Dialog>(IDD_RANDOM_GENERATOR_OWNER), IDC_OWNER_COMBO, 1);
}

// A treasure, an event or a monster with a message of its own.
template <class Object>
Kind withMessage(const char* name, i32 page, std::function<bool(const Object& object)> isOne = nullptr)
{
    return kindOf<Object>(name,
                          [isOne](const TGameMap&, const Object& object) {
                              return object.getMessage() != "Rain." && (!isOne || isOne(object));
                          },
                          [page](Dialog& front) { dialogs::type(turnToPage(front, page), IDC_MESSAGE_EDIT, "Rain."); },
                          [](Object& object) { object.setMessage("Rain."); });
}

// A deadline in the third week of the twelfth month.
template <class Object>
Kind withDeadline(const char* name)
{
    return kindOf<Object>(name,
                          [](const TGameMap& map, const Object& object) {
                              return map.getVersion() >= GAME_VERSION_AB && object.getPQuest()
                                  && object.getDeadline() == QUEST_NO_DEADLINE;
                          },
                          [](Dialog& front) {
                              press(front, IDC_DEADLINE_CHECK);
                              dialogs::type(front, IDC_MONTH_EDIT, "12");
                              dialogs::type(front, IDC_WEEK_EDIT, "3");
                          },
                          [](Object& object) { object.setDeadline(11 * kNumDaysPerMonth + 2 * kNumDaysPerWeek); });
}

// Something that the third player can own.
template <class Object>
Kind withOwner(const char* name, std::function<bool(const Object& object)> isOne)
{
    return kindOf<Object>(name,
                          [isOne](const TGameMap&, const Object& object) {
                              return object.getOwner() == ePlayerNone && isOne(object);
                          },
                          [](Dialog& front) { press(front, IDC_OWNER_PLAYER3_RADIO); },
                          [](Object& object) { object.setOwner(TPlayer(2)); });
}

// What a list offered when the player chose from it.
SpellID g_spell;
TPrimarySkill g_skill;

const std::vector<Kind> kKinds = {
    kindOf<TNonRandomHero>("a hero", [](const TGameMap&, const TNonRandomHero& hero) { return hero.getPatrol() != 10; },
                           [](Dialog& front) { choosePatrol(turnToPage(front, IDD_HERO_PROPS_GENERAL)); },
                           [](TNonRandomHero& hero) { hero.setPatrol(10); }),
    kindOf<TRandomHero>("a random hero", [](const TGameMap&, const TRandomHero& hero) { return hero.getPatrol() != 10; },
                        [](Dialog& front) { choosePatrol(turnToPage(front, IDD_RANDOM_HERO_PROPS_GENERAL)); },
                        [](TRandomHero& hero) { hero.setPatrol(10); }),
    kindOf<TPrison>("a prisoner", [](const TGameMap&, const TPrison& hero) { return !hero.getBCustomName(); },
                    [](Dialog& front) {
                        Dialog& page = turnToPage(front, IDD_PRISON_PROPS_GENERAL);
                        press(page, IDC_CUSTOMIZE_NAME_CHECK);
                        dialogs::type(page, IDC_NAME_EDIT, "Sir Bors");
                    },
                    [](TPrison& hero) {
                        hero.setBCustomName(true);
                        hero.setName("Sir Bors");
                    }),
    kindOf<THeroPlaceholder>("a hero placeholder",
                             [](const TGameMap&, const THeroPlaceholder& hero) {
                                 return !hero.hasHeroID() && hero.getPowerRank() != 7;
                             },
                             [](Dialog& front) { dialogs::type(front, IDC_POWER_RATING_EDIT, "7"); },
                             [](THeroPlaceholder& hero) { hero.setPowerRank(7); }),
    kindOf<TTown>("a town", [](const TGameMap&, const TTown& town) { return !town.getBCustomName(); },
                  [](Dialog& front) {
                      Dialog& page = turnToPage(front, IDD_TOWN_PROPS_GENERAL);
                      press(page, IDC_CUSTOMIZE_CHECK);
                      dialogs::type(page, IDC_NAME_EDIT, "Camelot");
                  },
                  [](TTown& town) {
                      town.setBCustomName(true);
                      town.setName("Camelot");
                  }),
    kindOf<TRandomGenerator>("a random dwelling",
                             [](const TGameMap&, const TRandomGenerator& object) { return object.getOwner() == ePlayerNone; },
                             chooseOwner, [](TRandomGenerator& object) { object.setOwner(ePlayerFirst); }),
    kindOf<TRandomlyAlignedGenerator>(
        "a random dwelling of a level",
        [](const TGameMap&, const TRandomlyAlignedGenerator& object) { return object.getOwner() == ePlayerNone; },
        chooseOwner, [](TRandomlyAlignedGenerator& object) { object.setOwner(ePlayerFirst); }),
    kindOf<TRandomlyLeveledGenerator>(
        "a random dwelling of a town",
        [](const TGameMap&, const TRandomlyLeveledGenerator& object) { return object.getOwner() == ePlayerNone; },
        chooseOwner, [](TRandomlyLeveledGenerator& object) { object.setOwner(ePlayerFirst); }),
    withOwner<TMine>("a mine",
                     [](const TMine& mine) { return mine.getType() == MINE && mine.getExtra() < kNumGameResourceTypes; }),
    withOwner<TGenerator>("a dwelling", [](const TGenerator&) { return true; }),
    withOwner<TFlaggableObject>("a lighthouse or a shipyard",
                                [](const TFlaggableObject& object) {
                                    return object.getType() == LIGHTHOUSE || object.getType() == SHIPYARD;
                                }),
    kindOf<TAbandonedMine>("an abandoned mine",
                           [](const TGameMap&, const TAbandonedMine& mine) {
                               return mine.getNumPotentialResources() > 1 && mine.getBIsPotentialResource(eResourceMercury);
                           },
                           [](Dialog& front) { press(front, IDC_RES2_CHECK); },
                           [](TAbandonedMine& mine) { mine.setBIsPotentialResource(eResourceMercury, false); }),
    kindOf<TGarrison>("a garrison",
                      [](const TGameMap& map, const TGarrison& garrison) {
                          return map.getVersion() >= GAME_VERSION_AB && garrison.getBRemovableUnits();
                      },
                      [](Dialog& front) { press(front, IDC_REMOVABLE_CHECK); },
                      [](TGarrison& garrison) { garrison.setBRemovableUnits(false); }),
    kindOf<THolyGrail>("the Grail", [](const TGameMap&, const THolyGrail& grail) { return grail.getRadius() != 55; },
                       [](Dialog& front) { dialogs::type(front, IDC_RADIUS_EDIT, "55"); },
                       [](THolyGrail& grail) { grail.setRadius(55); }),
    kindOf<TShrine>("a shrine", [](const TGameMap&, const TShrine& shrine) { return shrine.getSpell() == eSpellNone; },
                    [](Dialog& front) {
                        press(front, IDC_CUSTOM_SPELL_RADIO);
                        dialogs::choose(front, IDC_SPELL_LIST, 3);
                        g_spell = SpellID(front.get<dialogs::List>(IDC_SPELL_LIST).itemData(3));
                    },
                    [](TShrine& shrine) { shrine.setSpell(g_spell); }),
    kindOf<TSign>("a sign", [](const TGameMap&, const TSign& sign) { return sign.getText() != "Beware!\nDragons"; },
                  [](Dialog& front) { dialogs::type(front, IDC_SIGN_MESSAGE_EDIT, "Beware!\r\nDragons"); },
                  [](TSign& sign) { sign.setText("Beware!\nDragons"); }),
    kindOf<TScholar>("a scholar",
                     [](const TGameMap&, const TScholar& scholar) { return scholar.getRewardType() == TScholar::eRewardRandom; },
                     [](Dialog& front) {
                         press(front, IDC_PRI_SKILL_REWARD_RADIO);
                         dialogs::choose(front, IDC_PRI_SKILL_REWARD_COMBO, 2);
                         g_skill = TPrimarySkill(front.get<dialogs::Combo>(IDC_PRI_SKILL_REWARD_COMBO).itemData(2));
                     },
                     [](TScholar& scholar) {
                         scholar.setRewardType(TScholar::eRewardPrimarySkill);
                         scholar.setPrimarySkill(g_skill);
                     }),
    // The first skill of the list is the first of the alphabet.
    kindOf<TWitchHut>("a witch hut",
                      [](const TGameMap& map, const TWitchHut& hut) {
                          return map.getVersion() >= GAME_VERSION_AB && hut.getPotentialSkills()[eSecSkillSchoolOfAirMagic]
                              && hut.getPotentialSkills().count() > 1;
                      },
                      [](Dialog& front) { dialogs::toggle(front, IDC_POTENTIAL_SKILLS_LIST, 0); },
                      [](TWitchHut& hut) {
                          std::bitset<kNumSecSkills> skills = hut.getPotentialSkills();
                          skills[eSecSkillSchoolOfAirMagic] = false;
                          hut.setPotentialSkills(skills);
                      }),
    withDeadline<TSeersHut>("a seer's hut"),
    withDeadline<TQuestGuard>("a quest guard"),
    withMessage<TEvent>("an event", IDD_EVENT_PROPS_GENERAL),
    withMessage<TBlackBox>("Pandora's Box", IDD_BLACK_BOX_PROPS_GENERAL,
                           [](const TBlackBox& box) { return box.getType() == BLACK_BOX; }),
    withMessage<TMonster>("a monster", IDD_MONSTER_PROPS_GENERAL),
    withMessage<TGameArtifact>("an artifact", IDD_ARTIFACT_PROPS_GENERAL),
    withMessage<TSpellScroll>("a spell scroll", IDD_SPELL_SCROLL_PROPS_GENERAL),
    withMessage<TGameResource>("a resource", IDD_RESOURCE_PROPS_GENERAL),
};

struct Place {
    bool secondLayer = false;
    TMapLayerObjectID id = TGameMap::TLayer::s_kInvalidObjID;
};

// A pixel of the map that only this object covers, or none. Offsets of
// hitTest count from the lower right pixel of an object.
std::optional<dialogs::Point> pixelOf(const TGameMap& map, const Place& place)
{
    const TGameMap::TLayer& layer = map.getLayer(place.secondLayer);
    const auto covers = [&layer](TMapLayerObjectID id, i32 x, i32 y) {
        const TCell location = layer.getObjectLoc(id);
        const i32 left = (location.x() + 1) * 32 - 1 - x;
        const i32 up = (location.y() + 1) * 32 - 1 - y;
        const TGameObject& object = layer.getObject(id);
        return left >= 0 && up >= 0 && left < static_cast<i32>(object.getWidth()) * 32
            && up < static_cast<i32>(object.getHeight()) * 32
            && dynamic_cast<const TGUIGameObject&>(object).hitTest(0, left, up, eZoom100);
    };
    const TCell location = layer.getObjectLoc(place.id);
    const TGameObject& object = layer.getObject(place.id);
    for (i32 up = 2; up < static_cast<i32>(object.getHeight()) * 32; up += 3)
        for (i32 left = 2; left < static_cast<i32>(object.getWidth()) * 32; left += 3) {
            const dialogs::Point pixel = { (location.x() + 1) * 32 - 1 - left, (location.y() + 1) * 32 - 1 - up };
            if (pixel.x < 0 || pixel.y < 0 || pixel.x >= static_cast<i32>(map.getWidth()) * 32
                || pixel.y >= static_cast<i32>(map.getHeight()) * 32 || !covers(place.id, pixel.x, pixel.y))
                continue;
            bool alone = true;
            for (TGameMap::TLayer::TObjectIDIter other = layer.objectIDBegin(); alone && other != layer.objectIDEnd(); ++other)
                alone = *other == place.id || !covers(*other, pixel.x, pixel.y);
            if (alone)
                return pixel;
        }
    return std::nullopt;
}

std::optional<Place> findOne(const Kind& kind, const TGameMap& map)
{
    for (const bool secondLayer : { false, true }) {
        if (secondLayer && !map.isTwoLayer())
            continue;
        const TGameMap::TLayer& layer = map.getLayer(secondLayer);
        for (TGameMap::TLayer::TObjectIDIter id = layer.objectIDBegin(); id != layer.objectIDEnd(); ++id)
            if (kind.isOne(map, layer.getObject(*id)) && pixelOf(map, { secondLayer, *id }))
                return Place{ secondLayer, *id };
    }
    return std::nullopt;
}

// The last change once more, and into a file.
void save(Session& session, const std::string& name)
{
    session.command(ID_EDIT_REDO).command(ID_FILE_SAVE_AS).answer([](Dialog& front) {
        typeFile(front, platform::systemPathOf("properties.h3m"));
    });
    session.then([&session, name] {
        checkSame(session.bytes(), map_test::unpack(readFile("properties.h3m")), name + " in the saved file");
        platform::deleteFile("properties.h3m");
    });
}

void tryOne(dialogs::WindowPainter& window, const Kind& kind, const std::string& path, const Place& place)
{
    Session session(window, path);
    Edit edit(session, path);
    if (place.secondLayer)
        session.command(ID_VIEW_UNDERGROUND);
    session.command(ID_TOOLS_OBJECTS_TOWNS).then([&] {
        const TCell location = session.map().getLayer(place.secondLayer).getObjectLoc(place.id);
        session.edit().scroll(dialogs::Axis::Across, dialogs::ScrollStep::To, location.x() - 12);
        session.edit().scroll(dialogs::Axis::Down, dialogs::ScrollStep::To, location.y() - 12);
    });
    const auto point = [&session, place] {
        const std::optional<dialogs::Point> pixel = pixelOf(session.map(), place);
        if (!pixel)
            throw std::logic_error("the object is out of sight");
        session.point(pixel->x / 32, pixel->y / 32, pixel->x % 32 - 16, pixel->y % 32 - 16);
    };
    const auto doubleClick = [&session, point] {
        session.then(point).then([&session] { session.hand().doubleClick(); }).then([] {});
    };
    const auto close = [&session, &kind, place](i32 button) {
        session.answer([&session, &kind, place, button](Dialog& front) {
            check(session.edit().getSelectedObjectID() == place.id, std::string(kind.name) + " is the one that was clicked");
            kind.change(front);
            press(front, button);
        });
    };
    const auto model = [&kind, place](TMapDoc& doc) {
        doc.backupMap();
        kind.model(*doc.getPMap()->getPLayer(place.secondLayer)->getPObject(place.id));
    };

    const auto before = std::make_shared<std::string>();
    session.then([&session, before] { *before = session.bytes(); });
    doubleClick();
    close(IDCANCEL);
    session.then([&session, &kind, before] {
        checkSame(*before, session.bytes(), std::string(kind.name) + " with Cancel");
        check(!session.doc().canUndo() && !session.doc().IsModified(), std::string(kind.name) + ": Cancel is no step");
    });
    edit.compare(std::string(kind.name) + ", a double click",
                 [&] {
                     doubleClick();
                     close(IDOK);
                 },
                 model);
    edit.compare(std::string(kind.name) + ", the menu",
                 [&] {
                     session.then(point).then([&session] {
                         session.hand().button(true, SDL_BUTTON_RIGHT);
                         session.hand().button(false, SDL_BUTTON_RIGHT);
                     });
                     session.then([] {}).then([&session] { session.desktop().chooseFromContextMenu(ID_EDIT_PROPERTIES); });
                     close(IDOK);
                 },
                 model);
    save(session, kind.name);
    session.play();
}

void specifications(dialogs::WindowPainter& window)
{
    const std::string path = map_test::mapPath("Arrogance.h3m");
    Session session(window, path);
    Edit edit(session, path);
    const auto open = [&session] { session.command(ID_TOOLS_MAP_SPECIFICATIONS); };
    const auto rename = [&session](i32 button) {
        session.answer([button](Dialog& front) {
            dialogs::type(turnToPage(front, IDD_MAP_SPECS_GENERAL), IDC_MAP_NAME_EDIT, "The Long Way");
            press(front, button);
        });
    };
    const auto before = std::make_shared<std::string>();
    session.then([&session, before] { *before = session.bytes(); });
    open();
    rename(IDCANCEL);
    session.then([&session, before] {
        checkSame(*before, session.bytes(), "the specifications with Cancel");
        check(!session.doc().canUndo() && !session.doc().IsModified(), "Cancel is no step");
    });
    edit.compare("the map's name",
                 [&] {
                     open();
                     rename(IDOK);
                 },
                 [](TMapDoc& doc) {
                     doc.backupMap();
                     doc.getPMap()->setName("The Long Way");
                 });
    // The level that is in sight goes, after a question.
    session.command(ID_VIEW_UNDERGROUND);
    edit.compare("the underground deleted",
                 [&] {
                     open();
                     session.answer([](Dialog& front) {
                         press(turnToPage(front, IDD_MAP_SPECS_GENERAL), IDC_TWO_LEVEL_MAP_CHECK);
                         press(front, IDOK);
                     });
                     session.answer([](Dialog& question) { press(question, IDYES); });
                     session.then([&session] {
                         const dialogs::CommandState state = session.app().getMainFrame().state(ID_VIEW_UNDERGROUND);
                         check(!state.enabled && !state.checked, "the surface is in sight");
                     });
                 },
                 [](TMapDoc& doc) {
                     doc.backupMap();
                     doc.getPMap()->removeSecondLayer();
                 });
    session.command(ID_VIEW_UNDERGROUND).command(ID_VIEW_UNDERGROUND);
    save(session, "a map without its underground");
    session.play();
}

// A hero's properties confirmed, then the specifications cancelled: the map is
// as it was, and only the original takes it for a changed one.
void cancelledSpecifications(dialogs::WindowPainter& window)
{
    Session session(window, map_test::mapPath("Arrogance.h3m"));
    const auto before = std::make_shared<std::string>();
    session.then([&session, before] { *before = session.bytes(); });
    session.command(ID_TOOLS_MAP_SPECIFICATIONS).answer([](Dialog& front) {
        dialogs::Page& page = turnToPage(front, IDD_MAP_SPECS_AVAILABLE_HEROES);
        choose(page, IDC_HERO_LIST, 0);
        press(page, IDC_PROPERTIES_BUTTON);
    });
    session.answer([](Dialog& front) {
        dialogs::type(turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_GENERAL), IDC_NAME_EDIT, "Roald");
        press(front, IDOK);
    });
    session.answer([](Dialog& front) { press(front, IDCANCEL); });
    session.then([&session, before] {
        checkSame(*before, session.bytes(), "the specifications with a hero and Cancel");
        check(session.doc().IsModified() != map_test::kFixesBugs && session.doc().canUndo() != map_test::kFixesBugs,
              "whether Cancel after a hero's properties is a step");
    });
    session.play();
}

}

void map_window::properties(dialogs::WindowPainter& window)
{
    specifications(window);
    cancelledSpecifications(window);
    // The scenarios have no placeholder, only the maps of the campaigns do.
    const std::vector<map_test::CampaignMap> campaigns = map_test::campaignMaps();
    std::vector<bool> found(kKinds.size());
    const auto tryMap = [&](const TGameMap& map, const std::string& name, const std::function<std::string()>& pathOf) {
        for (size_t kind = 0; kind < kKinds.size(); ++kind) {
            if (found[kind])
                continue;
            const std::optional<Place> place = findOne(kKinds[kind], map);
            if (!place)
                continue;
            found[kind] = true;
            std::printf("%s: %s\n", kKinds[kind].name, name.c_str());
            tryOne(window, kKinds[kind], pathOf(), *place);
        }
    };
    for (const std::string& name : map_test::installedMaps())
        tryMap(*map_test::load(name), name, [&name] { return map_test::mapPath(name); });
    for (const map_test::CampaignMap& map : campaigns)
        tryMap(*map_test::load(map), map.name, [&map] {
            writeFile("campaign.h3m", map.data);
            return std::string("campaign.h3m");
        });
    for (size_t kind = 0; kind < kKinds.size(); ++kind)
        check(found[kind], std::string("the maps have ") + kKinds[kind].name);
}
