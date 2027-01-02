// Every kind of field of the heroes' dialogs changed by a scripted player on
// a small map of its own: with Cancel the map stays what it was, with OK it
// has what the player entered.
#include "dialogs_heroes.h"

#include <cstdio>
#include <functional>
#include <memory>

#include "Dialogs/Layout.h"
#include "Dialogs/Script.h"
#include "Editor/ArtifactsDlg.h"
#include "Editor/EditArtifactDlg.h"
#include "Editor/EditCreatureStackDlg.h"
#include "Editor/HeroPlaceholderPropsDlg.h"
#include "Editor/HeroPropsSheet.h"
#include "Editor/HeroPrototypePropsSheet.h"
#include "Editor/MapEditorText.h"
#include "Editor/ObjectTypeTable.h"
#include "Editor/Resources.h"
#include "Editor/SelectArtifactDlg.h"
#include "Editor/SelectHeroClassDlg.h"
#include "Editor/Town.h"
#include "map_test.h"

namespace {

using namespace dialogs;
using map_test::check;
using map_test::kFixesBugs;
using map_test::unpackedBytes;

i32 g_checked = 0;

std::string written(const std::string& value) { return "\"" + value + "\""; }
std::string written(const utf8::Text& value) { return written(value.bytes()); }
std::string written(utf8::View value) { return written(std::string(value.bytes())); }
std::string written(const char* value) { return written(std::string(value)); }
template <class Value>
std::string written(Value value) { return std::to_string(static_cast<long long>(value)); }

template <class Actual, class Expected>
void checkEqual(const Actual& actual, const Expected& expected, const std::string& text)
{
    ++g_checked;
    if (written(actual) != written(expected))
        map_test::fail("%s: %s, not %s", text.c_str(), written(actual).c_str(), written(expected).c_str());
}

void expect(bool condition, const std::string& text)
{
    ++g_checked;
    check(condition, text);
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
    throw TRuntimeError("no such object in the palette");
}

// A map of grass.
TGameMap makeMap(EGameVersion version)
{
    TGameMap map(&g_client, version, TGameMap::TSize(0), false);
    for (u32 y = 0; y < map.getHeight(); ++y)
        for (u32 x = 0; x < map.getWidth(); ++x)
            map.getPLayer(false)->getPCell(x, y)->setTerrainType(eTerrainGrass);
    return map;
}

TMapLayerObjectID place(TGameMap& map, const TObjectType& type, TPlayer owner)
{
    std::auto_ptr<TGameObject> object = map.createObject(type, owner);
    TTileExtent changed;
    for (u32 y = 0; y < map.getHeight(); ++y)
        for (u32 x = 0; x < map.getWidth(); ++x)
            if (map.isValidPlacement(*object, false, x, y))
                return map.placeObject(false, object, TTilePoint(x, y), &changed);
    throw TRuntimeError("no place for the object");
}

TMapLayerObjectID placeHero(TGameMap& map, THeroClass heroClass, TPlayer owner)
{
    return place(map, THero::s_akClassTraits[heroClass].m_objType, owner);
}

// Players are on the map when they have something there.
void placePlayers(TGameMap& map, i32 count)
{
    for (i32 player = 0; player < count; ++player)
        placeHero(map, eClassAlchemist, TPlayer(player));
}

template <class Object>
const Object& objectAt(const TGameMap& map, TMapLayerObjectID id)
{
    return dynamic_cast<const Object&>(*map.getPObject(false, id));
}

// --- The player -------------------------------------------------------------

using Edit = std::function<void(Dialog& front, Script& script)>;

// Runs a dialog twice with the same edits, first closed with Cancel and then
// with OK.
template <class Make>
void editTwice(const std::string& name, TGameMap& map, Make make, const Edit& edit)
{
    const std::string before = unpackedBytes(map);
    for (i32 button : { IDCANCEL, IDOK }) {
        Script script;
        Desktop desktop(script, kMapEditorResources);
        auto dialog = make(map);
        script.then([&](Dialog& front) {
            edit(front, script);
            press(front, button);
        });
        checkEqual(dialog->run(), button, name + ": its answer");
        expect(script.isDone() && desktop.dialogs().empty(), name + ": it is gone");
        expect(dialog->wasModified() == (button == IDOK), name + ": whether it changed something");
        if (button == IDCANCEL)
            map_test::checkSame(before, unpackedBytes(map), name + " with Cancel");
    }
    expect(before != unpackedBytes(map), name + ": OK changes the map");
}

// The item with a number, or -1.
i32 itemWith(const Dialog& dialog, i32 id, intptr_t data)
{
    return dialog.get<ItemControl>(id).itemWith(data);
}

void chooseWith(Dialog& dialog, i32 id, intptr_t data)
{
    const i32 index = itemWith(dialog, id, data);
    if (index == -1)
        throw std::logic_error("control " + std::to_string(id) + " has no item for " + std::to_string(data));
    choose(dialog, id, index);
}

std::string textOf(const Dialog& dialog, i32 id) { return dialog.control(id).text().bytes(); }
bool isUsable(const Dialog& dialog, i32 id) { return dialog.control(id).isUsable(); }

// --- The pages that all heroes have -------------------------------------------

// Without a creature a custom army holds OK off.
void editCreatures(Dialog& front)
{
    Page& page = turnToPage(front, IDD_HERO_PROPS_CREATURES);
    Dialog& army = page.get<Dialog>(IDD_ARMY);
    expect(!isUsable(army, IDC_TYPE_COMBO1), "an army that is not custom cannot be changed");
    press(page, IDC_CUSTOMIZE_CHECK);
    expect(isUsable(army, IDC_TYPE_COMBO1) && !isUsable(army, IDC_QTY_EDIT1), "an empty stack has no quantity");
    expect(!front.control(IDOK).isEnabled(), "a custom army without creatures holds OK off");
    chooseWith(army, IDC_TYPE_COMBO1, eCreaturePikeman);
    expect(front.control(IDOK).isEnabled(), "one creature is enough");
    checkEqual(textOf(army, IDC_QTY_EDIT1), "1", "one of a new creature");
    type(army, IDC_QTY_EDIT1, "250");
    chooseWith(army, IDC_TYPE_COMBO2, eCreatureGriffin);
    checkEqual(textOf(army, IDC_QTY_EDIT1), "250", "the quantity stays");
    step(army, IDC_QTY_SPIN2, 4);
    checkEqual(textOf(army, IDC_QTY_EDIT2), "5", "the spin steps the quantity");
    chooseWith(army, IDC_TYPE_COMBO3, eCreaturePikeman);
    type(army, IDC_QTY_EDIT3, "0");
    army.get<Combo>(IDC_TYPE_COMBO1).focus();
    checkEqual(textOf(army, IDC_TYPE_COMBO3), kSelNoneStr, "a quantity of 0 empties the stack");
    expect(!isUsable(army, IDC_QTY_EDIT3) && textOf(army, IDC_QTY_EDIT3).empty(), "and its quantity");
    press(page, IDC_CUSTOMIZE_CHECK);
    checkEqual(textOf(army, IDC_TYPE_COMBO1), kSelNoneStr, "an army that is not custom shows no stacks");
    press(page, IDC_CUSTOMIZE_CHECK);
    checkEqual(textOf(army, IDC_TYPE_COMBO1) + textOf(army, IDC_QTY_EDIT1),
               std::string(akCreatureTypeTraits[eCreaturePikeman].m_name.bytes()) + "250", "a custom one has them again");
    press(page, IDC_GROUPED_RADIO);
}

void checkCreatures(const THero& hero)
{
    TArmy army;
    army[0] = TCreatureStack(eCreaturePikeman, 250);
    army[1] = TCreatureStack(eCreatureGriffin, 5);
    expect(hero.getBCustomArmy() && hero.getArmy() == army && hero.getBGroupedFormation(), "the army");
}

void editPrimarySkills(Dialog& skills)
{
    type(skills, IDC_ATTACK_EDIT, "12");
    step(skills, IDC_ATTACK_SPIN, 1);
    type(skills, IDC_DEFENSE_EDIT, "");
    type(skills, IDC_SPELL_POWER_EDIT, "99");
    step(skills, IDC_SPELL_POWER_SPIN, 1);
    type(skills, IDC_KNOWLEDGE_EDIT, "7");
}

void checkPrimarySkills(const TArray<u32, kNumPrimarySkills>& skills)
{
    checkEqual(skills[ePriSkillAttack], 13, "attack");
    checkEqual(skills[ePriSkillDefense], 0, "defense, left empty");
    checkEqual(skills[ePriSkillPower], 99, "spell power, at its limit");
    checkEqual(skills[ePriSkillKnowledge], 7, "knowledge");
}

// A skill can be in one slot only.
void editSecondarySkills(Dialog& skills)
{
    for (i32 slot : { IDC_SKILL_COMBO1, IDC_SKILL_COMBO2, IDC_SKILL_COMBO3 })
        if (skills.get<Combo>(slot).itemData(skills.get<Combo>(slot).selected()) != eSecSkillNone)
            chooseWith(skills, slot, eSecSkillNone);
    expect(!isUsable(skills, IDC_MASTERY_COMBO1), "no mastery without a skill");
    chooseWith(skills, IDC_SKILL_COMBO1, eSecSkillArchery);
    checkEqual(textOf(skills, IDC_MASTERY_COMBO1), THero::s_akSkillMasteryTraits[0].m_name, "a new skill is basic");
    checkEqual(itemWith(skills, IDC_SKILL_COMBO2, eSecSkillArchery), -1, "the other slots do not offer it");
    chooseWith(skills, IDC_MASTERY_COMBO1, eMasteryBasic + 2);
    chooseWith(skills, IDC_SKILL_COMBO3, eSecSkillPathfinding);
    chooseWith(skills, IDC_SKILL_COMBO1, eSecSkillLuck);
    checkEqual(textOf(skills, IDC_MASTERY_COMBO1), THero::s_akSkillMasteryTraits[2].m_name,
               "another skill keeps the mastery");
    checkEqual(itemWith(skills, IDC_SKILL_COMBO2, eSecSkillArchery), 1, "a freed skill is back in its place");
}

void checkSecondarySkills(const THeroPrototype::TSecondarySkills& skills)
{
    THeroPrototype::TSecondarySkills expected;
    expected[eSecSkillPathfinding] = eMasteryBasic;
    expected[eSecSkillLuck] = TSkillMastery(eMasteryBasic + 2);
    expect(skills == expected, "the secondary skills");
}

// Adds an artifact through its editor: the first one that a place offers and
// that is no combination, which would take other places too.
TArtifact addArtifact(Dialog& artifacts, Script& script, i32 slot)
{
    TArtifact added = eArtifactNone;
    script.then([&added, slot](Dialog& front) {
        expect(!front.control(IDOK).isEnabled(), "OK waits for an artifact");
        chooseWith(front, IDC_WHERE_COMBO, slot);
        const Combo& combo = front.get<Combo>(IDC_ARTIFACT_COMBO);
        i32 index = 0;
        while (artifactCombination(TArtifact(combo.itemData(index))) != NO_ARTIFACT_COMBINATION)
            ++index;
        choose(front, IDC_ARTIFACT_COMBO, index);
        added = TArtifact(combo.itemData(index));
        press(front, IDOK);
    });
    press(artifacts, IDC_ARTIFACTS_ADD_BUTTON);
    return added;
}

struct Artifacts {
    TArtifact head;
    TArtifact carried;
};

// Leaves one artifact on the head, one in the backpack and the spellbook.
Artifacts editArtifacts(Dialog& front, Dialog& artifacts, Script& script)
{
    Table& list = artifacts.get<Table>(IDC_ARTIFACTS_LIST);
    if (list.count() > 0)
        press(artifacts, IDC_ARTIFACTS_REMOVE_ALL_BUTTON);
    expect(list.count() == 0 && !isUsable(artifacts, IDC_ARTIFACTS_REMOVE_ALL_BUTTON)
               && !isUsable(artifacts, IDC_ARTIFACTS_EDIT_BUTTON),
           "an empty list can only grow");
    Artifacts added;
    added.head = addArtifact(artifacts, script, eArtifactSlotHead);
    const TArtifact neck = addArtifact(artifacts, script, eArtifactSlotNeck);
    added.carried = addArtifact(artifacts, script, TArtifactsDlg::s_kBackpackSlot);
    checkEqual(list.count(), 3, "three artifacts");
    checkEqual(list.cell(1, 0), akArtifactTraits[neck].m_name, "in the order they came");
    checkEqual(list.cell(0, 1), akArtifactSlotTraits[eArtifactSlotHead].m_name, "with their places");
    list.clickColumn(1);
    checkEqual(list.cell(0, 1), kBackpackStr, "in the order of the places");
    list.clickColumn(0);
    for (i32 row = 1; row < list.count(); ++row)
        expect(!comesBefore(list.cell(row, 0), list.cell(row - 1, 0)), "in the order of the names");

    i32 row = 0;
    while (list.cell(row, 0) != akArtifactTraits[neck].m_name)
        ++row;
    choose(artifacts, IDC_ARTIFACTS_LIST, row);
    // A double click edits; the editor offers the artifact's own place.
    script.then([](Dialog& editor) {
        expect(itemWith(editor, IDC_WHERE_COMBO, eArtifactSlotNeck) != -1
                   && itemWith(editor, IDC_WHERE_COMBO, eArtifactSlotHead) == -1,
               "the free places and the artifact's own");
        chooseWith(editor, IDC_WHERE_COMBO, eArtifactSlotFeet);
        expect(textOf(editor, IDC_ARTIFACT_COMBO).empty() && !editor.control(IDOK).isEnabled(),
               "a necklace is no shoe");
        press(editor, IDCANCEL);
    });
    list.doubleClick();
    checkEqual(list.selected(), row, "the artifact is back after Cancel");
    list.focus();
    front.pressKey({ Key::Delete });
    checkEqual(list.count(), 2, "the Delete key removes it");
    if (!artifacts.get<Button>(IDC_HAS_SPELLBOOK_CHECK).check())
        press(artifacts, IDC_HAS_SPELLBOOK_CHECK);
    return added;
}

void checkArtifacts(const THeroPrototype::TArtifactContainer& artifacts, const Artifacts& expected)
{
    THeroPrototype::TArtifactContainer container;
    container.setSlot(eArtifactSlotHead, expected.head);
    container.setSlot(eArtifactSlotSpellbook, eArtifactSpellbook);
    container.getPBackpack()->insert(expected.carried);
    expect(artifacts == container, "the artifacts");
}

// Checks the first two spells that are not checked. Before Shadow of Death a
// hero keeps one.
std::bitset<kNumSpells> editSpells(Dialog& spells, EGameVersion version)
{
    const CheckList& list = spells.get<CheckList>(IDC_SPELLS_LIST);
    std::vector<i32> toggled;
    for (i32 index = 0; toggled.size() < 2; ++index)
        if (!list.check(index)) {
            toggle(spells, IDC_SPELLS_LIST, index);
            toggled.push_back(index);
        }
    expect((list.check(toggled[0]) == 1) == (version >= GAME_VERSION_SOD) && list.check(toggled[1]) == 1,
           "the first spell gives way before Shadow of Death");
    std::bitset<kNumSpells> known;
    for (i32 index = 0; index < list.count(); ++index)
        known[list.itemData(index)] = list.check(index) != 0;
    return known;
}

// --- Heroes ---------------------------------------------------------------------

// What a map of a game before the hero's fields existed cannot change.
void checkVersion(Dialog& front, EGameVersion version)
{
    const bool ab = version >= GAME_VERSION_AB;
    const bool sod = version >= GAME_VERSION_SOD;
    Page& general = turnToPage(front, front.find(IDD_HERO_PROPS_GENERAL) ? IDD_HERO_PROPS_GENERAL : IDD_PRISON_PROPS_GENERAL);
    checkEqual(isUsable(general, IDC_FEMALE_RADIO), ab, "a gender");
    checkEqual(isUsable(turnToPage(front, IDD_HERO_PROPS_BIOGRAPHY), IDC_CUSTOM_BIOGRAPHY_CHECK), ab, "a biography");
    checkEqual(isUsable(turnToPage(front, IDD_HERO_PROPS_SPELLS), IDC_CUSTOM_SPELLS_CHECK), ab, "spells");
    checkEqual(isUsable(turnToPage(front, IDD_HERO_PROPS_PRI_SKILLS), IDC_CUSTOMIZE_CHECK), sod, "primary skills");
    const Page& creatures = turnToPage(front, IDD_HERO_PROPS_CREATURES);
    checkEqual(itemWith(creatures.get<Dialog>(IDD_ARMY), IDC_TYPE_COMBO1, eCreaturePixie) != -1, ab, "pixies");
}

struct General {
    THeroID hero;
    i32 portrait;
};

// The name, experience, portrait, gender and patrol of a hero of the game's.
General editIdentity(Dialog& front, Page& page, const TGameMap& map)
{
    General general;
    Combo& identity = page.get<Combo>(IDC_IDENTITY_COMBO);
    choose(page, IDC_IDENTITY_COMBO, (identity.selected() + 1) % identity.count());
    general.hero = THeroID(identity.itemData(identity.selected()));
    const THeroPrototype& definition = map.getHeroPrototype(general.hero);
    checkEqual(textOf(page, IDC_NAME_EDIT), definition.getName(), "the name of the hero");
    checkEqual(textOf(turnToPage(front, IDD_HERO_PROPS_BIOGRAPHY), IDC_BIOGRAPHY_EDIT).empty(),
               definition.getBiography().empty(), "its biography");
    const Dialog& attack = turnToPage(front, IDD_HERO_PROPS_PRI_SKILLS).get<Dialog>(IDD_PRIMARY_SKILLS);
    checkEqual(textOf(attack, IDC_ATTACK_EDIT), std::to_string(definition.getPrimarySkills()[ePriSkillAttack]),
               "its attack");
    turnToPage(front, page.id());

    press(page, IDC_CUSTOMIZE_NAME_CHECK);
    expect(page.control(IDC_NAME_EDIT).hasFocus() && textOf(page, IDC_NAME_EDIT).empty(), "a name to type");
    expect(!front.control(IDOK).isEnabled(), "a blank name holds OK off");
    type(page, IDC_NAME_EDIT, "Sir Bors");
    expect(front.control(IDOK).isEnabled(), "a name lets it go");
    type(page, IDC_NAME_EDIT, "  ");
    expect(!front.control(IDOK).isEnabled(), "spaces are no name");
    press(page, IDC_CUSTOMIZE_NAME_CHECK);
    expect(front.control(IDOK).isEnabled(), "without a custom name OK is free");
    press(page, IDC_CUSTOMIZE_NAME_CHECK);
    type(page, IDC_NAME_EDIT, "Sir Bors");

    expect(!isUsable(page, IDC_EXPERIENCE_COMBO), "the hero's own experience");
    press(page, IDC_CUSTOMIZE_EXPERIENCE_CHECK);
    choose(page, IDC_EXPERIENCE_COMBO, 4);
    checkEqual(textOf(page, IDC_EXPERIENCE_COMBO), "4500", "that of the fifth level");
    type(page, IDC_EXPERIENCE_COMBO, "4711");

    Picture& portrait = page.get<Picture>(IDC_PORTRAIT);
    expect(portrait.image().width == 58 && portrait.image().height == 64, "the hero's portrait");
    press(page, IDC_CUSTOMIZE_PORTRAIT_CHECK);
    const u32 version = portrait.version();
    step(page, IDC_PORTRAIT_SPIN, 1);
    step(page, IDC_PORTRAIT_SPIN, 1);
    expect(portrait.version() == version + 2, "another portrait with each step");
    general.portrait = page.get<Spin>(IDC_PORTRAIT_SPIN).position();
    chooseWith(page, IDC_PATROL_COMBO, 5);
    return general;
}

void checkIdentity(const TIdentifiedHero& hero, const General& general)
{
    checkEqual(hero.getHeroID(), general.hero, "the hero");
    expect(hero.getBCustomName() && hero.getName() == "Sir Bors", "the name");
    expect(hero.getBCustomExperience() && hero.getExperience() == 4711, "the experience");
    expect(hero.getBCustomPortrait() && hero.getPortrait() == general.portrait, "the portrait");
    checkEqual(hero.getPatrol(), 5, "the patrol radius");
}

// What a hero of the game's and a prisoner have in common.
struct Edited {
    General general;
    Artifacts artifacts;
    std::bitset<kNumSpells> spells;
};

Edited editHero(Dialog& front, Script& script, Page& page, const TGameMap& map)
{
    const EGameVersion version = map.getVersion();
    Edited edited;
    edited.general = editIdentity(front, page, map);
    if (version >= GAME_VERSION_AB) {
        press(page, IDC_FEMALE_RADIO);
        Page& biography = turnToPage(front, IDD_HERO_PROPS_BIOGRAPHY);
        press(biography, IDC_CUSTOM_BIOGRAPHY_CHECK);
        type(biography, IDC_BIOGRAPHY_EDIT, "Born.\r\nLived.");
        press(biography, IDC_CUSTOM_BIOGRAPHY_CHECK);
        press(biography, IDC_CUSTOM_BIOGRAPHY_CHECK);
        checkEqual(textOf(biography, IDC_BIOGRAPHY_EDIT), "Born.\r\nLived.", "a custom biography is kept");
        Page& spells = turnToPage(front, IDD_HERO_PROPS_SPELLS);
        press(spells, IDC_CUSTOM_SPELLS_CHECK);
        edited.spells = editSpells(spells.get<Dialog>(IDD_SPELLS), version);
    }
    editCreatures(front);
    if (version >= GAME_VERSION_SOD) {
        Page& primary = turnToPage(front, IDD_HERO_PROPS_PRI_SKILLS);
        press(primary, IDC_CUSTOMIZE_CHECK);
        editPrimarySkills(primary.get<Dialog>(IDD_PRIMARY_SKILLS));
        press(primary, IDC_CUSTOMIZE_CHECK);
        press(primary, IDC_CUSTOMIZE_CHECK);
    }
    Page& secondary = turnToPage(front, IDD_HERO_PROPS_SEC_SKILLS);
    press(secondary, IDC_CUSTOMIZE_CHECK);
    editSecondarySkills(secondary.get<Dialog>(IDD_SECONDARY_SKILLS));
    press(secondary, IDC_CUSTOMIZE_CHECK);
    press(secondary, IDC_CUSTOMIZE_CHECK);
    Page& artifacts = turnToPage(front, IDD_HERO_PROPS_ARTIFACTS);
    press(artifacts, IDC_CUSTOMIZE_CHECK);
    edited.artifacts = editArtifacts(front, artifacts.get<Dialog>(IDD_ARTIFACTS), script);
    press(artifacts, IDC_CUSTOMIZE_CHECK);
    press(artifacts, IDC_CUSTOMIZE_CHECK);
    return edited;
}

void checkHero(const TIdentifiedHero& hero, const Edited& edited, EGameVersion version)
{
    checkIdentity(hero, edited.general);
    checkCreatures(hero);
    expect(hero.getBCustomSecondarySkills(), "custom secondary skills");
    checkSecondarySkills(hero.getSecondarySkills());
    expect(hero.getBCustomArtifacts(), "custom artifacts");
    checkArtifacts(hero.getArtifacts(), edited.artifacts);
    if (version >= GAME_VERSION_AB) {
        checkEqual(hero.getSex(), eSexMale + 1, "the gender");
        expect(hero.getBCustomBiography() && hero.getBiography() == "Born.\nLived.", "the biography");
        expect(hero.getBCustomSpells() && hero.getSpells() == edited.spells, "the spells");
    }
    if (version >= GAME_VERSION_SOD) {
        expect(hero.getBCustomPrimarySkills(), "custom primary skills");
        checkPrimarySkills(hero.getPrimarySkills());
    }
}

void editHeroes(EGameVersion version)
{
    const std::string game = " of version " + std::to_string(version);
    TGameMap map = makeMap(version);
    const TMapLayerObjectID id = placeHero(map, eClassKnight, TPlayer(0));
    Edited edited;
    editTwice("a hero" + game, map,
              [id](TGameMap& of) { return std::make_unique<TNonRandomHeroPropsSheet>(&of, false, id, true); },
              [&](Dialog& front, Script& script) {
                  checkVersion(front, version);
                  Page& page = turnToPage(front, IDD_HERO_PROPS_GENERAL);
                  checkEqual(textOf(page, IDC_CLASS_NAME_STATIC), THero::s_akClassTraits[eClassKnight].m_name, "the class");
                  chooseWith(page, IDC_PLAYER_COMBO, 2);
                  edited = editHero(front, script, page, map);
              });
    const TNonRandomHero& hero = objectAt<TNonRandomHero>(map, id);
    checkEqual(hero.getOwner(), 2, "the owner");
    checkHero(hero, edited, version);

    // The same map again: the sheet shows what was entered.
    Script script;
    Desktop desktop(script, kMapEditorResources);
    TNonRandomHeroPropsSheet sheet(&map, false, id, true);
    script.then([&](Dialog& front) {
        const Page& general = turnToPage(front, IDD_HERO_PROPS_GENERAL);
        checkEqual(textOf(general, IDC_NAME_EDIT), "Sir Bors", "the name again");
        checkEqual(textOf(general, IDC_EXPERIENCE_COMBO), "4711", "the experience again");
        const Dialog& army = turnToPage(front, IDD_HERO_PROPS_CREATURES).get<Dialog>(IDD_ARMY);
        checkEqual(textOf(army, IDC_QTY_EDIT2), "5", "the army again");
        press(front, IDOK);
    });
    sheet.run();
    expect(!sheet.wasModified(), "and OK changes nothing");

    const TMapLayerObjectID prison = place(map, paletteType(PRISON), ePlayerNone);
    editTwice("a prisoner" + game, map,
              [prison](TGameMap& of) { return std::make_unique<TPrisonPropsSheet>(&of, false, prison); },
              [&](Dialog& front, Script& nested) {
                  checkVersion(front, version);
                  Page& page = turnToPage(front, IDD_PRISON_PROPS_GENERAL);
                  Combo& classes = page.get<Combo>(IDC_CLASS_COMBO);
                  checkEqual(itemWith(page, IDC_CLASS_COMBO, eClassPlaneswalker) != -1, version >= GAME_VERSION_AB,
                             "Conflux heroes");
                  chooseWith(page, IDC_CLASS_COMBO, eClassDruid);
                  const Combo& identity = page.get<Combo>(IDC_IDENTITY_COMBO);
                  for (i32 index = 0; index < identity.count(); ++index)
                      checkEqual(THero::s_akTraits[identity.itemData(index)].m_class, eClassDruid, "a druid");
                  checkEqual(identity.selected(), 0, "the first of them");
                  checkEqual(classes.text(), THero::s_akClassTraits[eClassDruid].m_name, "the class");
                  edited = editHero(front, nested, page, map);
              });
    checkHero(objectAt<TPrison>(map, prison), edited, version);
}

void editRandomHero()
{
    TGameMap map = makeMap(GAME_VERSION_SOD);
    const TMapLayerObjectID id = placeHero(map, THeroClass(kNumHeroClasses), TPlayer(1));
    editTwice("a random hero", map,
              [id](TGameMap& of) { return std::make_unique<TRandomHeroPropsSheet>(&of, false, id, true); },
              [](Dialog& front, Script&) {
                  Page& page = turnToPage(front, IDD_RANDOM_HERO_PROPS_GENERAL);
                  chooseWith(page, IDC_PLAYER_COMBO, 0);
                  checkEqual(textOf(page, IDC_EXPERIENCE_COMBO), "0", "no experience");
                  press(page, IDC_CUSTOMIZE_EXPERIENCE_CHECK);
                  type(page, IDC_EXPERIENCE_COMBO, "1500");
                  chooseWith(page, IDC_PATROL_COMBO, 0);
                  Page& creatures = turnToPage(front, IDD_HERO_PROPS_CREATURES);
                  press(creatures, IDC_CUSTOMIZE_CHECK);
                  chooseWith(creatures.get<Dialog>(IDD_ARMY), IDC_TYPE_COMBO7, akRandomCreatureTraits[3].m_creatureType);
              });
    const TRandomHero& hero = objectAt<TRandomHero>(map, id);
    checkEqual(hero.getOwner(), 0, "its owner");
    expect(hero.getBCustomExperience() && hero.getExperience() == 1500, "its experience");
    checkEqual(hero.getPatrol(), 0, "it stands still");
    expect(hero.getArmy()[6] == TCreatureStack(akRandomCreatureTraits[3].m_creatureType, 1), "a random creature");

    // The map of another program can have a radius that the list does not offer.
    dynamic_cast<TRandomHero&>(*map.getPLayer(false)->getPObject(id)).setPatrol(20);
    const std::string before = unpackedBytes(map);
    Script script;
    const Desktop desktop(script, kMapEditorResources);
    TRandomHeroPropsSheet sheet(&map, false, id, true);
    script.then([](Dialog& front) {
        const Page& page = turnToPage(front, IDD_RANDOM_HERO_PROPS_GENERAL);
        checkEqual(page.get<Combo>(IDC_PATROL_COMBO).selected(), -1, "a patrol radius of 20 is not in the list");
        press(front, IDOK);
    });
    sheet.run();
    expect(!sheet.wasModified(), "OK keeps it");
    map_test::checkSame(before, unpackedBytes(map), "a random hero with a foreign patrol radius");
}

// The hero in a town is edited through the town's place, and its owner is the
// town's.
void editVisitingHero()
{
    TGameMap map = makeMap(GAME_VERSION_SOD);
    const TMapLayerObjectID town = place(map, paletteType(TOWN), TPlayer(1));
    const TMapLayerObjectID id = placeHero(map, eClassRanger, TPlayer(1));
    const std::auto_ptr<TGameObject> visitor = objectAt<TNonRandomHero>(map, id).clone();
    TTileExtent changed;
    map.removeObject(false, id, &changed);
    map.setVisitingHero(dynamic_cast<const THero*>(visitor.get()), false, town);
    editTwice("a visiting hero", map,
              [town](TGameMap& of) { return std::make_unique<TNonRandomHeroPropsSheet>(&of, false, town, false); },
              [](Dialog& front, Script&) {
                  Page& page = turnToPage(front, IDD_HERO_PROPS_GENERAL);
                  checkEqual(page.get<Combo>(IDC_PLAYER_COMBO).count(), 1, "no other owner");
                  chooseWith(page, IDC_PATROL_COMBO, 10);
              });
    checkEqual(objectAt<TTown>(map, town).getPVisitingHero()->getPatrol(), 10, "its patrol radius");
}

// --- Placeholders -----------------------------------------------------------------

void editPlaceholder()
{
    TGameMap map = makeMap(GAME_VERSION_SOD);
    const TMapLayerObjectID id = place(map, paletteType(HERO_PLACEHOLDER), TPlayer(0));
    const auto make = [id](TGameMap& of) { return std::make_unique<THeroPlaceholderPropsDlg>(&of, false, id); };
    editTwice("a placeholder's power rating", map, make, [](Dialog& front, Script&) {
        expect(!isUsable(front, IDC_CLASS_COMBO), "any hero has no class");
        chooseWith(front, IDC_OWNER_COMBO, 2);
        type(front, IDC_POWER_RATING_EDIT, "9");
        front.get<Combo>(IDC_OWNER_COMBO).focus();
        checkEqual(textOf(front, IDC_POWER_RATING_EDIT), "8", "8 is the highest");
        step(front, IDC_POWER_RATING_SPIN, -2);
    });
    const THeroPlaceholder& placeholder = objectAt<THeroPlaceholder>(map, id);
    checkEqual(placeholder.getOwner(), 2, "its owner");
    checkEqual(placeholder.getPowerRank(), 6, "its power rating");

    THeroID chosen = eHeroNone;
    editTwice("a placeholder's hero", map, make, [&chosen](Dialog& front, Script&) {
        press(front, IDC_SPECIFIC_HERO_RADIO);
        expect(!isUsable(front, IDC_POWER_RATING_EDIT) && textOf(front, IDC_POWER_RATING_EDIT).empty(),
               "a specific hero has no power rating");
        chooseWith(front, IDC_CLASS_COMBO, eClassWizard);
        choose(front, IDC_IDENTITY_COMBO, 2);
        const Combo& heroes = front.get<Combo>(IDC_IDENTITY_COMBO);
        chosen = THeroID(heroes.itemData(heroes.selected()));
        checkEqual(THero::s_akTraits[chosen].m_class, eClassWizard, "a wizard");
    });
    checkEqual(objectAt<THeroPlaceholder>(map, id).getHeroID(), chosen, "its hero");

    editTwice("a placeholder of any hero again", map, make, [](Dialog& front, Script&) {
        press(front, IDC_ANY_HERO_RADIO);
        checkEqual(textOf(front, IDC_POWER_RATING_EDIT), "1", "the lowest power rating");
        expect(textOf(front, IDC_IDENTITY_COMBO).empty() && !isUsable(front, IDC_IDENTITY_COMBO), "and no hero");
    });
    expect(!objectAt<THeroPlaceholder>(map, id).hasHeroID(), "no hero");
}

// --- The heroes of the map's specifications ------------------------------------------

void editDefinition()
{
    TGameMap map = makeMap(GAME_VERSION_SOD);
    placePlayers(map, 3);
    const THeroID hero = *THero::s_akClassTraits[eClassCleric].m_heroes.begin();
    const auto make = [hero](TGameMap& of) { return std::make_unique<THeroPrototypePropsSheet>(of, hero); };
    i32 portrait = 0;
    Artifacts artifacts = {};
    std::bitset<kNumSpells> spells;
    editTwice("a hero's definition", map, make, [&](Dialog& front, Script& script) {
        Page& page = turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_GENERAL);
        checkEqual(textOf(page, IDC_CLASS_NAME_STATIC), THero::s_akClassTraits[eClassCleric].m_name, "the class");
        type(page, IDC_NAME_EDIT, "");
        expect(!front.control(IDOK).isEnabled(), "a blank name holds OK off");
        type(page, IDC_NAME_EDIT, "Abbot");
        expect(front.control(IDOK).isEnabled(), "a name lets it go");
        type(page, IDC_EXPERIENCE_COMBO, "2000");
        step(page, IDC_PORTRAIT_SPIN, 1);
        portrait = page.get<Spin>(IDC_PORTRAIT_SPIN).position();
        press(page, page.radio(IDC_MALE_RADIO) == 0 ? IDC_FEMALE_RADIO : IDC_MALE_RADIO);
        expect(!isUsable(page, IDC_EVENT_PLAYER4_CHECK), "a player who is not on the map hires nobody");
        for (i32 player : { IDC_EVENT_PLAYER1_CHECK, IDC_EVENT_PLAYER2_CHECK, IDC_EVENT_PLAYER3_CHECK })
            press(page, player);
        expect(!front.control(IDOK).isEnabled(), "somebody must be able to hire the hero");
        press(page, IDC_EVENT_PLAYER2_CHECK);
        expect(front.control(IDOK).isEnabled(), "one player is enough");
        type(turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_BIOGRAPHY), IDC_BIOGRAPHY_EDIT, "One\r\nTwo");
        editPrimarySkills(turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_PRI_SKILLS).get<Dialog>(IDD_PRIMARY_SKILLS));
        editSecondarySkills(turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_SEC_SKILLS).get<Dialog>(IDD_SECONDARY_SKILLS));
        artifacts = editArtifacts(
            front, turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_ARTIFACTS).get<Dialog>(IDD_ARTIFACTS), script);
        spells = editSpells(turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_SPELLS).get<Dialog>(IDD_SPELLS), GAME_VERSION_SOD);
    });
    const THeroPrototype& definition = map.getHeroPrototype(hero);
    checkEqual(definition.getName(), "Abbot", "the name");
    checkEqual(definition.getExperience(), 2000, "the experience");
    checkEqual(definition.getPortrait(), portrait, "the portrait");
    expect(definition.getSex() != THero::s_akTraits[hero].m_prototype.getSex(), "the gender");
    expect(!definition.getAvailability()[0] && definition.getAvailability()[1] && !definition.getAvailability()[2]
               && definition.getAvailability()[3],
           "the second player hires the hero, and those who are not there stay as they were");
    checkEqual(definition.getBiography(), "One\nTwo", "the biography");
    checkPrimarySkills(definition.getPrimarySkills());
    checkSecondarySkills(definition.getSecondarySkills());
    checkArtifacts(definition.getArtifacts(), artifacts);
    expect(definition.getSpells() == spells, "the spells");
}

// --- The dialogs that pick one thing ---------------------------------------------------

template <class DialogClass>
i32 runWith(DialogClass& dialog, Script& script, const Script::Step& step)
{
    script.then(step);
    return dialog.run();
}

void pickThings()
{
    Script script;
    Desktop desktop(script, kMapEditorResources);
    {
        THeroClassMask mask;
        mask.set();
        mask[eClassKnight] = false;
        TSelectHeroClassDlg dialog(mask, GAME_VERSION_ROE);
        const i32 answer = runWith(dialog, script, [](Dialog& front) {
            expect(!front.control(IDOK).isEnabled(), "OK waits for a class");
            checkEqual(front.get<List>(IDC_HERO_CLASS_LIST).count(), eClassPlaneswalker,
                       "neither the knights nor the Conflux, but the random class");
            checkEqual(itemWith(front, IDC_HERO_CLASS_LIST, eClassKnight), -1, "no knights");
            chooseWith(front, IDC_HERO_CLASS_LIST, eClassWarlock);
            front.get<List>(IDC_HERO_CLASS_LIST).doubleClick();
        });
        expect(answer == IDOK && dialog.getHeroClass() == eClassWarlock, "a double click picks the class");
    }
    {
        TSelectHeroClassDlg dialog(THeroClassMask().set(), GAME_VERSION_AB);
        runWith(dialog, script, [](Dialog& front) {
            chooseWith(front, IDC_HERO_CLASS_LIST, eClassPlaneswalker);
            press(front, IDCANCEL);
        });
        checkEqual(dialog.getHeroClass(), kNumHeroClasses, "Cancel leaves the random class");
    }
    for (EGameVersion version : { GAME_VERSION_ROE, GAME_VERSION_AB, GAME_VERSION_SOD }) {
        i32 last = eArtifactNone;
        TSelectArtifactDlg dialog(version, eArtifactNone);
        runWith(dialog, script, [&last](Dialog& front) {
            expect(!front.control(IDOK).isEnabled(), "OK waits for an artifact");
            const List& list = front.get<List>(IDC_ARTIFACT_LIST);
            for (i32 index = 0; index < list.count(); ++index)
                last = std::max(last, static_cast<i32>(list.itemData(index)));
            chooseWith(front, IDC_ARTIFACT_LIST, last);
            press(front, IDOK);
        });
        checkEqual(dialog.getArtifact(), last, "the last artifact");
        const i32 count = version == GAME_VERSION_ROE ? kNumRoEArtifacts : version == GAME_VERSION_AB ? kNumABArtifacts : kNumArtifacts;
        expect(last < count, "of this game");
        TSelectArtifactDlg again(version, last);
        runWith(again, script, [last](Dialog& front) {
            const List& list = front.get<List>(IDC_ARTIFACT_LIST);
            expect(list.itemData(list.selected()) == last && list.top() == list.selected(), "the artifact in sight");
            press(front, IDCANCEL);
        });
    }
    {
        std::bitset<kNumCreatureTypes> allowed;
        allowed.set();
        allowed[eCreaturePikeman] = false;
        TEditCreatureStackDlg dialog(GAME_VERSION_ROE, allowed);
        checkEqual(dialog.getStack().getCreatureType(), eCreaturePikeman + 1, "the first creature that is allowed");
        runWith(dialog, script, [](Dialog& front) {
            checkEqual(itemWith(front, IDC_TYPE_COMBO, eCreaturePikeman), -1, "no pikemen");
            checkEqual(itemWith(front, IDC_TYPE_COMBO, eCreaturePixie), -1, "no pixies");
            const Combo& creatures = front.get<Combo>(IDC_TYPE_COMBO);
            const auto rank = [&creatures](i32 index) {
                const TCreatureTypeTraits& traits = akCreatureTypeTraits[creatures.itemData(index)];
                return (traits.townType == eTownNeutral ? 100 : traits.townType) * 10 + traits.level;
            };
            for (i32 index = 1; index < creatures.count(); ++index)
                expect(rank(index - 1) <= rank(index), "the creatures by town and level");
            chooseWith(front, IDC_TYPE_COMBO, eCreatureGriffin);
            type(front, IDC_STACK_QUANTITY_EDIT, "0");
            creatures.parent()->get<Combo>(IDC_TYPE_COMBO).focus();
            checkEqual(textOf(front, IDC_STACK_QUANTITY_EDIT), "1", "at least one");
            step(front, IDC_STACK_QUANTITY_SPIN, 5);
            press(front, IDOK);
        });
        expect(dialog.getStack() == TCreatureStack(eCreatureGriffin, 6), "the stack");
        TEditCreatureStackDlg again(TCreatureStack(eCreaturePikeman, 7), GAME_VERSION_ROE, allowed);
        runWith(again, script, [](Dialog& front) {
            checkEqual(textOf(front, IDC_TYPE_COMBO), akCreatureTypeTraits[eCreaturePikeman].m_name,
                       "a stack's own creature is allowed");
            type(front, IDC_STACK_QUANTITY_EDIT, "8");
            press(front, IDCANCEL);
        });
        expect(again.getStack() == TCreatureStack(eCreaturePikeman, 7), "Cancel keeps the stack");
    }
}

// A worn combination artifact takes a place of each of its parts, though it
// shows only its own; a full backpack takes nothing.
void combineArtifacts()
{
    Script script;
    Desktop desktop(script, kMapEditorResources);
    TGameMap map = makeMap(GAME_VERSION_SOD);
    THeroPrototypePropsSheet sheet(map, THeroID(0));
    script.then([&script](Dialog& front) {
        Dialog& panel = turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_ARTIFACTS).get<Dialog>(IDD_ARTIFACTS);
        TArtifactsDlg& artifacts = dynamic_cast<TArtifactsDlg&>(panel);
        THeroPrototype::TArtifactContainer container;
        // The Angelic Alliance: a sword that needs the head, the neck, the
        // torso, the left hand and the feet.
        container.setSlot(eArtifactSlotRightHand, eArtifactAngelicAlliance);
        for (u32 count = 0; count < TArtifactsDlg::s_kMaxBackpackSize; ++count)
            container.getPBackpack()->insert(eArtifactAngelicAlliance);
        artifacts.setArtifacts(container);
        expect(artifacts.getArtifacts() == container, "the list has what it was given");
        script.then([](Dialog& editor) {
            checkEqual(itemWith(editor, IDC_WHERE_COMBO, TArtifactsDlg::s_kBackpackSlot), -1, "the backpack is full");
            for (i32 slot : { eArtifactSlotHead, eArtifactSlotNeck, eArtifactSlotTorso, eArtifactSlotLeftHand, eArtifactSlotFeet })
                checkEqual(itemWith(editor, IDC_WHERE_COMBO, slot), -1, "the place of a part");
            expect(itemWith(editor, IDC_WHERE_COMBO, eArtifactSlotShoulders) != -1, "the shoulders are free");
            press(editor, IDCANCEL);
        });
        press(panel, IDC_ARTIFACTS_ADD_BUTTON);
        press(front, IDCANCEL);
    });
    sheet.run();
}

// --- What the original gets wrong -------------------------------------------------------

// A build with the fixes gets all of it right but the custom spells.

void showRetailBugs()
{
    Script script;
    Desktop desktop(script, kMapEditorResources);
    TGameMap map = makeMap(GAME_VERSION_SOD);
    placePlayers(map, 1);
    const THeroID hired = *THero::s_akClassTraits[eClassCleric].m_heroes.begin();
    THeroPrototype definition = map.getHeroPrototype(hired);
    definition.setAvailability(TPlayerMask());
    map.setHeroPrototype(hired, definition);
    THeroPrototypePropsSheet sheet(map, hired);
    script.then([](Dialog& front) {
        Page& page = turnToPage(front, IDD_HERO_PROTOTYPE_PROPS_GENERAL);
        expect(front.control(IDOK).isEnabled() == !kFixesBugs, "retail bug: OK for a hero whom nobody can hire");
        press(page, IDC_EVENT_PLAYER1_CHECK);
        expect(front.control(IDOK).isEnabled(), "OK for a hero whom one player can hire");
        press(page, IDC_EVENT_PLAYER1_CHECK);
        expect(front.control(IDOK).isEnabled() == !kFixesBugs, "retail bug: and again");
        press(front, IDCANCEL);
    });
    sheet.run();

    const TMapLayerObjectID id = placeHero(map, eClassKnight, TPlayer(0));
    const THeroID knight = objectAt<TNonRandomHero>(map, id).getHeroID();
    definition = map.getHeroPrototype(knight);
    definition.setExperience(777);
    map.setHeroPrototype(knight, definition);
    TNonRandomHero& hero = dynamic_cast<TNonRandomHero&>(*map.getPLayer(false)->getPObject(id));
    hero.setBCustomArmy(true);
    TNonRandomHeroPropsSheet heroSheet(&map, false, id, true);
    script.then([](Dialog& front) {
        Page& creatures = turnToPage(front, IDD_HERO_PROPS_CREATURES);
        Dialog& army = creatures.get<Dialog>(IDD_ARMY);
        expect(front.control(IDOK).isEnabled() == !kFixesBugs, "retail bug: OK for a custom army without creatures");
        chooseWith(army, IDC_TYPE_COMBO1, eCreaturePikeman);
        expect(front.control(IDOK).isEnabled(), "OK for an army with a creature");
        chooseWith(army, IDC_TYPE_COMBO1, eCreatureNone);
        expect(front.control(IDOK).isEnabled() == !kFixesBugs, "retail bug: and again");

        Page& spells = turnToPage(front, IDD_HERO_PROPS_SPELLS);
        press(spells, IDC_CUSTOM_SPELLS_CHECK);
        toggle(spells.get<Dialog>(IDD_SPELLS), IDC_SPELLS_LIST, 0);
        press(spells, IDC_CUSTOM_SPELLS_CHECK);
        press(spells, IDC_CUSTOM_SPELLS_CHECK);
        checkEqual(spells.get<Dialog>(IDD_SPELLS).get<CheckList>(IDC_SPELLS_LIST).check(0), 0,
                   "retail bug: the custom spells are gone");

        Page& general = turnToPage(front, IDD_HERO_PROPS_GENERAL);
        const Combo& identity = general.get<Combo>(IDC_IDENTITY_COMBO);
        choose(general, IDC_IDENTITY_COMBO, identity.selected() == 0 ? 1 : 0);
        checkEqual(textOf(general, IDC_EXPERIENCE_COMBO), "0", "the experience of another hero");
        press(general, IDC_CUSTOMIZE_EXPERIENCE_CHECK);
        press(general, IDC_CUSTOMIZE_EXPERIENCE_CHECK);
        checkEqual(textOf(general, IDC_EXPERIENCE_COMBO), kFixesBugs ? "0" : "777", "retail bug: that of the hero before");
        press(front, IDCANCEL);
    });
    heroSheet.run();

    hero.setBCustomArmy(false);
    hero.setBCustomName(true);
    hero.setName(" ");
    TNonRandomHeroPropsSheet nameSheet(&map, false, id, true);
    script.then([](Dialog& front) {
        Page& general = turnToPage(front, IDD_HERO_PROPS_GENERAL);
        expect(front.control(IDOK).isEnabled() == !kFixesBugs, "retail bug: OK for a blank custom name");
        type(general, IDC_NAME_EDIT, "Roald");
        expect(front.control(IDOK).isEnabled(), "OK for a name");
        type(general, IDC_NAME_EDIT, " ");
        expect(front.control(IDOK).isEnabled() == !kFixesBugs, "retail bug: and again");
        press(front, IDCANCEL);
    });
    nameSheet.run();
}

}

void heroes_test::edits()
{
    // An edit that a dialog does not allow ends only its own part.
    const auto part = [](const char* name, const std::function<void()>& run) {
        try {
            run();
        } catch (const std::exception& error) {
            map_test::fail("%s: %s", name, error.what());
        }
    };
    part("Restoration of Erathia", [] { editHeroes(GAME_VERSION_ROE); });
    part("Armageddon's Blade", [] { editHeroes(GAME_VERSION_AB); });
    part("Shadow of Death", [] { editHeroes(GAME_VERSION_SOD); });
    part("random hero", editRandomHero);
    part("visiting hero", editVisitingHero);
    part("placeholder", editPlaceholder);
    part("definition", editDefinition);
    part("pickers", pickThings);
    part("combinations", combineArtifacts);
    part("retail bugs", showRetailBugs);
    std::printf("%d checks of edits\n", g_checked);
}
