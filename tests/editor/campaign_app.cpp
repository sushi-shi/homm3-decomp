// The campaign editor's dialogs and commands, run by a script without a
// window, on the campaigns of an installed game.
//
//     homm3_editor_campaign_app unchanged|edits|commands work-folder
//
//   unchanged  every campaign is opened, OK is pressed in every dialog that can
//              be reached with the values that are there, and the file it is
//              saved to is the same
//   edits      each kind of field is changed through the dialogs' controls,
//              saved and loaded again; and Cancel leaves everything as it was
//   commands   the commands of the menus, with their questions and files
//
// HOMM3_DATA names the game, and HOMM3_USER_DATA the player's folder. Without
// a game the test is skipped (exit status 77).
#include <stdlib.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <optional>
#include <set>

#include "../../src/Platform/Host.h"
#include "../dialogs/check.h"
#include "shipped_campaigns.h"

#include "artifact.h"
#include "campaignmovie.h"
#include "campaignmusic.h"
#include "creaturetype.h"
#include "CampaignEditor/CampaignEditor.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/CampaignFile.h"
#include "CampaignEditor/CampaignPropsDlg.h"
#include "CampaignEditor/NewCampaignDlg.h"
#include "CampaignEditor/Resources.h"
#include "CampaignEditor/ScenarioPropsSheet.h"
#include "CampaignEditor/Town.h"
#include "Dialogs/Script.h"
#include "Platform/File.h"
#include "Editor/EditorSettings.h"
#include "Platform/Folder.h"

using namespace dialogs;

namespace {

utf8::Text g_workFolder;

// The pages of the scenario properties sheet, by their tabs.
enum { ePageGeneral, ePagePrologue, ePageEpilogue, ePageCrossover, ePageStartingOptions, kNumPages };

// --- What the player does -----------------------------------------------------

Dialog& page(Dialog& sheet)
{
    auto* pSheet = dynamic_cast<Sheet*>(&sheet);
    if (!pSheet)
        throw std::logic_error("dialog " + std::to_string(sheet.id()) + ", \"" + sheet.text().bytes() + "\", has no pages");
    return *pSheet->activePage();
}

void turnTo(Dialog& sheet, i32 index)
{
    for (Control* control : sheet.children())
        if (control->kind() == Kind::TabStrip)
            static_cast<TabStrip*>(control)->choose(index);
}

// The one of a page's or a dialog's panels that shows.
Dialog& panel(Dialog& dialog)
{
    for (Control* control : dialog.children())
        if (control->kind() == Kind::Panel && control->isVisible())
            return static_cast<Dialog&>(*control);
    throw std::logic_error("dialog " + std::to_string(dialog.id()) + " shows no panel");
}

// The item with a text, which must be there.
void chooseText(Dialog& dialog, i32 id, const std::string& text)
{
    const auto& items = dialog.get<ItemControl>(id);
    for (i32 index = 0; index < items.count(); ++index)
        if (items.itemText(index).bytes() == text) {
            choose(dialog, id, index);
            return;
        }
    throw std::logic_error("control " + std::to_string(id) + " does not offer \"" + text + "\"");
}

// The item with a number.
void chooseData(Dialog& dialog, i32 id, intptr_t data)
{
    const i32 index = dialog.get<ItemControl>(id).itemWith(data);
    if (index == -1)
        throw std::logic_error("control " + std::to_string(id) + " does not offer " + std::to_string(data));
    choose(dialog, id, index);
}

// Files are asked for in the library's own dialog, which has no window
// system to ask.
// A name, or a path from the top, which is typed as the system writes it.
void answerFile(Script& script, const utf8::Text& name)
{
    const auto path = name.startsWith("/") ? platform::systemPathOf(name) : name;
    script.then([path](Dialog& front) { typeFile(front, path); });
}

void answer(Script& script, i32 id, const std::string& expected)
{
    script.then([id, expected](Dialog& front) {
        std::string text;
        for (Control* control : front.children())
            if (control->kind() == Kind::Text)
                text = control->text().bytes();
        check(text.find(expected) != std::string::npos, "a message says \"" + expected + "\", not \"" + text + "\"");
        press(front, id);
    });
}

// --- Unchanged ------------------------------------------------------------------

// The list of the panel of the starting options, whichever it is.
List& choicesOf(Dialog& sheet)
{
    for (Control* control : panel(page(sheet)).children())
        if (control->kind() == Kind::List)
            return static_cast<List&>(*control);
    throw std::logic_error("a panel of the starting options has a list");
}

u32 countChoices(const TScenario& scenario)
{
    const TScenarioStartingOptions* pOptions = scenario.getStartingOptions();
    if (const auto* pBonus = dynamic_cast<const TScenarioOptionsBonus*>(pOptions))
        return pBonus->getBonuses().size();
    if (const auto* pCrossover = dynamic_cast<const TScenarioOptionsCrossoverScenario*>(pOptions))
        return pCrossover->getChoices().size();
    if (const auto* pHero = dynamic_cast<const TScenarioOptionsStartingHero*>(pOptions))
        return pHero->getChoices().size();
    return 0;
}

// Every closed list that the player can use shows an item: a value of the
// campaign that a dialog did not offer would leave none selected.
void checkOffered(const Dialog& dialog, const std::string& name)
{
    for (const Control* control : dialog.children()) {
        if (control->kind() == Kind::Panel && control->isVisible())
            checkOffered(static_cast<const Dialog&>(*control), name);
        if (control->kind() == Kind::Combo && control->isUsable())
            check(static_cast<const Combo*>(control)->selected() != -1,
                  name + ": the value of control " + std::to_string(control->id()) + " is offered");
    }
}

// OK in every dialog of the campaign, with nothing changed. Returns how many
// dialogs were open.
i32 pressOKEverywhere(Script& script, TCampaignDoc& doc, const std::string& name)
{
    i32 count = 0;
    const auto pressOK = [&count, &name](Dialog& front) {
        ++count;
        checkOffered(front, name);
        press(front, IDOK);
    };
    script.then(pressOK);
    TCampaignPropsDlg props(&doc);
    checkEqual(props.run(), i32{ IDOK }, name + ": OK closes the campaign's properties");
    for (i32 scenario = 0; scenario < getNumRegions(doc.getCampaign()->getMapTraits()); ++scenario) {
        const u32 choices = countChoices(doc.getCampaign()->getScenario(scenario));
        for (i32 index = 0; index < kNumPages; ++index)
            script.then([index, &name](Dialog& front) {
                checkOffered(page(front), name);
                turnTo(front, index);
            });
        for (u32 choice = 0; choice < choices; ++choice) {
            script.then([choice](Dialog& front) {
                choicesOf(front).choose(choice);
                press(panel(page(front)), IDC_EDIT_BUTTON);
            });
            script.then(pressOK);
        }
        // The starting options are read again when their page comes back.
        script.then([](Dialog& front) { turnTo(front, ePageGeneral); });
        script.then([](Dialog& front) { turnTo(front, ePageStartingOptions); });
        script.then(pressOK);
        TScenarioPropsSheet sheet(&doc, scenario);
        checkEqual(sheet.run(), i32{ IDOK }, name + ": OK closes the scenario's properties");
        check(!sheet.wasModified(), name + ", scenario " + std::to_string(scenario) + " is as it was");
    }
    check(script.isDone(), name + ": every step was taken");
    return count;
}

void testUnchanged(const std::string& dataFolder)
{
    i32 campaigns = 0;
    i32 dialogs = 0;
    for (const TOpenCampaign& shipped : openShippedCampaigns(dataFolder)) {
        const auto path = g_workFolder + "/shipped.h3c";
        const auto savedPath = g_workFolder + "/saved.h3c";
        writeBytes(path, shipped.m_data);
        Script script;
        const Desktop desktop(script, kCampaignEditorResources);
        CampaignEditorSettings settings("test.toml");
        TRecentFiles recentFiles(settings);
        TCampaignDoc doc(&recentFiles);
        check(doc.OnOpenDocument(path), shipped.m_name + " opens");
        try {
            dialogs += pressOKEverywhere(script, doc, shipped.m_name);
        } catch (const std::exception& error) {
            check(false, shipped.m_name + ": " + error.what());
        }
        check(!doc.IsModified(), shipped.m_name + " is not modified");
        check(doc.OnSaveDocument(savedPath), shipped.m_name + " is saved");
        checkSame(shipped.m_name, shipped.m_data, readBytes(savedPath));
        ++campaigns;
    }
    checkEqual(campaigns, 27, "the shipped campaigns that the editor opens");
    printf("%d campaigns, OK in %d dialogs\n", campaigns, dialogs);
}

// A file of another program can have what the lists do not offer: here a movie
// and an artifact of The Shadow of Death in a campaign for Armageddon's Blade,
// and a bonus for a hero whom the player does not have. OK keeps them.
void testForeignValues(const std::string& dataFolder)
{
    for (const TOpenCampaign& shipped : openShippedCampaigns(dataFolder)) {
        if (shipped.m_version != eCampaignVersionArmageddonsBlade)
            continue;
        TCampaign campaign = shipped.m_campaign;
        i32 scenario = 0;
        while (campaign.getScenario(scenario).getMap() == NULL)
            ++scenario;
        const TCampaignScenarioMap& map = *campaign.getScenario(scenario).getMap();
        i32 player = 0;
        while (!map.getPlayer(player).isHumanPlayable())
            ++player;
        i32 hero = 0;
        while (map.getPlayer(player).getHeroes().count(hero) != 0)
            ++hero;
        campaign.modifyScenario(scenario).setPrologue(
            std::auto_ptr<TScenarioPrologue>(new TScenarioPrologue(CAMPAIGN_MOVIE_COUNT - 1, CAMPAIGN_MUSIC_CUE_COUNT - 1, "")));
        std::vector<TStartingBonusPtr> bonuses;
        bonuses.push_back(std::auto_ptr<TScenarioStartingBonus>(new TScenarioBonusArtifact(hero, kNumArtifacts - 1)));
        campaign.setScenarioStartingOptions(
            scenario, std::auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsBonus(player, bonuses)));
        const std::string expected = save(campaign, shipped.m_version);
        const auto path = g_workFolder + "/foreign.h3c";
        writeBytes(path, expected);

        Script script;
        const Desktop desktop(script, kCampaignEditorResources);
        CampaignEditorSettings settings("test.toml");
        TRecentFiles recentFiles(settings);
        TCampaignDoc doc(&recentFiles);
        check(doc.OnOpenDocument(path), "a campaign with foreign values opens");
        script.then([](Dialog& front) {
            turnTo(front, ePagePrologue);
            checkEqual(page(front).get<Combo>(IDC_MOVIE_COMBO).selected(), -1, "a movie that is not offered is not shown");
            turnTo(front, ePageStartingOptions);
            choicesOf(front).choose(0);
            press(panel(page(front)), IDC_EDIT_BUTTON);
        });
        script.then([](Dialog& front) { press(front, IDOK); });
        script.then([](Dialog& front) { press(front, IDOK); });
        TScenarioPropsSheet sheet(&doc, scenario);
        sheet.run();
        check(!sheet.wasModified(), "foreign values stay");
        checkSame("foreign values", expected, save(*doc.getCampaign(), doc.getVersion()));
        return;
    }
    check(false, "there is a campaign for Armageddon's Blade");
}

// --- Edits ------------------------------------------------------------------------

// The same edit twice: through the controls of the dialogs, and in the model
// that the result is compared with.
struct TEdit {
    Script& m_script;
    TCampaign& m_expected;
    i32 m_scenario;

    TScenario& expected() const { return m_expected.modifyScenario(m_scenario); }
    void then(Script::Step step) { m_script.then(std::move(step)); }
};

void editGeneralPage(TEdit edit)
{
    TScenario& expected = edit.expected();
    const i32 color = (expected.getRegionColor() + 1) % kNumPlayers;
    const i32 difficulty = (expected.getDifficulty() + 1) % TScenario::kNumDifficulties;
    edit.then([color, difficulty](Dialog& front) {
        turnTo(front, ePageGeneral);
        chooseData(page(front), IDC_REGION_COLOR_COMBO, color);
        chooseData(page(front), IDC_DIFFICULTY_COMBO, difficulty);
        type(page(front), IDC_MESSAGE_EDIT, "The first line\r\nand the second");
    });
    expected.setRegionColor(color);
    expected.setDifficulty(difficulty);
    expected.setRegionDesc("The first line\nand the second");
}

// Turns each prerequisite that can be changed around.
void editPrerequisites(TEdit edit)
{
    for (i32 other = 0; other < getNumRegions(edit.m_expected.getMapTraits()); ++other) {
        const bool offered = other != edit.m_scenario && edit.m_expected.getScenario(other).getMap() != NULL
                             && !edit.m_expected.getBPrerequisite(other, edit.m_scenario);
        const bool direct = edit.m_expected.getBDirectPrerequisite(edit.m_scenario, other);
        if (!offered || (!direct && edit.m_expected.getBPrerequisite(edit.m_scenario, other)))
            continue;
        edit.then([other, direct](Dialog& front) {
            turnTo(front, ePageGeneral);
            CheckList& list = page(front).get<CheckList>(IDC_PREREQUISITE_LIST);
            const i32 item = list.itemWith(other);
            checkEqual(list.check(item) != 0, direct, "a direct prerequisite is checked");
            toggle(page(front), IDC_PREREQUISITE_LIST, item);
        });
        edit.m_expected.setBPrerequisite(edit.m_scenario, other, !direct);
    }
}

void editPrologue(TEdit edit, i32 pageIndex, bool isThere)
{
    edit.then([pageIndex, isThere](Dialog& front) {
        turnTo(front, pageIndex);
        Dialog& prologue = page(front);
        checkEqual(prologue.get<Button>(IDC_HAS_PROLOGUE_CHECK).check() != 0, isThere, "a prologue is checked");
        if (!isThere) {
            check(!prologue.control(IDC_MOVIE_COMBO).isUsable(), "without one there is nothing to choose");
            press(prologue, IDC_HAS_PROLOGUE_CHECK);
        }
        chooseData(prologue, IDC_MOVIE_COMBO, 5);
        check(!prologue.get<Picture>(IDC_PREVIEW_STATIC).image().pixels.empty(), "the movie has a preview");
        chooseData(prologue, IDC_MUSIC_LIST, 3);
        type(prologue, IDC_MESSAGE_EDIT, "Long ago\r\n\r\nand far away");
    });
}

void removePrologue(TEdit edit, i32 pageIndex)
{
    edit.then([pageIndex](Dialog& front) {
        turnTo(front, pageIndex);
        press(page(front), IDC_HAS_PROLOGUE_CHECK);
        check(page(front).get<Picture>(IDC_PREVIEW_STATIC).image().pixels.empty(), "and no preview without a movie");
    });
}

std::auto_ptr<TScenarioPrologue> newPrologue()
{
    return std::auto_ptr<TScenarioPrologue>(new TScenarioPrologue(5, 3, "Long ago\n\nand far away"));
}

void editCrossover(TEdit edit)
{
    TScenarioCrossover crossover = edit.expected().getCrossover();
    crossover.setBRetained(TScenarioCrossover::eRetainExperience,
                           !crossover.getBRetained(TScenarioCrossover::eRetainExperience));
    crossover.setBRetained(TScenarioCrossover::eRetainArtifacts,
                           !crossover.getBRetained(TScenarioCrossover::eRetainArtifacts));
    std::bitset<TScenarioCrossover::kNumCreatures> creatures;
    creatures.set(eCreatureAngel);
    crossover.setCreatures(creatures);
    std::bitset<TScenarioCrossover::kNumArtifacts> artifacts = crossover.getArtifacts();
    artifacts.flip(eArtifactCentaursAxe);
    crossover.setArtifacts(artifacts);
    edit.then([](Dialog& front) {
        turnTo(front, ePageCrossover);
        Dialog& options = page(front);
        press(options, IDC_EXPERIENCE_CHECK);
        press(options, IDC_ARTIFACTS_CHECK);
        CheckList& list = options.get<CheckList>(IDC_CREATURE_LIST);
        press(options, IDC_ALL_BUTTON);
        check(list.check(0) && list.check(list.count() - 1), "All checks every creature");
        press(options, IDC_NONE_BUTTON);
        check(!list.check(0) && !list.check(list.count() - 1), "and None none");
        toggle(options, IDC_CREATURE_LIST, list.itemWith(eCreatureAngel));
        toggle(options, IDC_ARTIFACT_LIST, options.get<CheckList>(IDC_ARTIFACT_LIST).itemWith(eArtifactCentaursAxe));
    });
    edit.expected().setCrossover(crossover);
}

// A bonus of every kind: how the player makes it, and what it should be.
struct TBonusEdit {
    i32 m_radio;
    std::function<void(Dialog& panel)> m_enter;
    TStartingBonusPtr m_bonus;
};

TStartingBonusPtr own(TScenarioStartingBonus* pBonus)
{
    return TStartingBonusPtr(std::auto_ptr<TScenarioStartingBonus>(pBonus));
}

std::vector<TBonusEdit> makeBonusEdits()
{
    TArray<u32, kNumPrimarySkills> skills(0);
    skills[0] = 3;
    skills[3] = 12;
    return {
        { IDC_SPELL_RADIO, [](Dialog& panel) { chooseData(panel, IDC_SCROLL_SPELL_COMBO, eSpellFireWall); },
          own(new TScenarioBonusSpell(kMostPowerfulHero, eSpellFireWall)) },
        { IDC_CREATURE_RADIO,
          [](Dialog& panel) {
              chooseData(panel, IDC_CREATURE_COMBO, eCreatureGriffin);
              type(panel, IDC_STACK_QUANTITY_EDIT, "25");
              step(panel, IDC_STACK_QUANTITY_SPIN, 1);
          },
          own(new TScenarioBonusCreature(kMostPowerfulHero, TCreatureStack(eCreatureGriffin, 26))) },
        { IDC_BUILDING_RADIO, [](Dialog& panel) { chooseData(panel, IDC_BUILDING_COMBO, eBuildingCitadel); },
          own(new TScenarioBonusBuilding(eBuildingCitadel)) },
        { IDC_ARTIFACT_RADIO, [](Dialog& panel) { chooseData(panel, IDC_ARTIFACT_COMBO, eArtifactCentaursAxe); },
          own(new TScenarioBonusArtifact(kMostPowerfulHero, eArtifactCentaursAxe)) },
        { IDC_SPELL_SCROLL_RADIO, [](Dialog& panel) { chooseData(panel, IDC_SCROLL_SPELL_COMBO, eSpellMagicBolt); },
          own(new TScenarioBonusSpellScroll(kMostPowerfulHero, eSpellMagicBolt)) },
        { IDC_PRIMARY_SKILL_RADIO,
          [](Dialog& panel) {
              check(!panel.root().control(IDOK).isUsable(), "a bonus of no skill at all cannot be given");
              type(panel, IDC_ATTACK_EDIT, "3");
              type(panel, IDC_KNOWLEDGE_EDIT, "12");
              check(panel.root().control(IDOK).isUsable(), "one of some can");
          },
          own(new TScenarioBonusPrimarySkill(kMostPowerfulHero, skills)) },
        { IDC_SECONDARY_SKILL_RADIO,
          [](Dialog& panel) {
              chooseData(panel, IDC_SECONDARY_SKILL_COMBO, 2);
              chooseData(panel, IDC_MASTERY_COMBO, 3);
          },
          own(new TScenarioBonusSecondarySkill(kMostPowerfulHero, 2, 3)) },
        { IDC_RESOURCE_RADIO,
          [](Dialog& panel) {
              chooseData(panel, IDC_RESOURCE_COMBO, kWoodAndOre);
              type(panel, IDC_AMOUNT_EDIT, "0");
              panel.control(IDC_RESOURCE_COMBO).focus();
              checkEqual(panel.control(IDC_AMOUNT_EDIT).text(), "1", "an amount of 0 becomes 1");
              type(panel, IDC_AMOUNT_EDIT, "750");
          },
          own(new TScenarioBonusResource(kWoodAndOre, 750)) },
    };
}

void clearChoices(Dialog& front)
{
    List& list = choicesOf(front);
    while (list.count() > 0) {
        list.choose(0);
        front.pressKey({ Key::Delete });
    }
    check(!panel(page(front)).control(IDC_EDIT_BUTTON).isUsable(), "without a choice there is nothing to edit");
    check(panel(page(front)).control(IDC_ADD_BUTTON).isUsable(), "but room for a new one");
}

// Three of the bonuses at most, for a player.
void editBonuses(TEdit edit, i32 player, const std::vector<TBonusEdit>& all, size_t first)
{
    std::vector<TStartingBonusPtr> bonuses;
    edit.then([player](Dialog& front) {
        turnTo(front, ePageStartingOptions);
        press(page(front), IDC_BONUS_OPTIONS_RADIO);
        clearChoices(front);
        chooseData(panel(page(front)), IDC_PLAYER_COMBO, player);
    });
    for (size_t index = first; index < std::min(all.size(), first + kMaxStartingChoices); ++index) {
        const TBonusEdit& bonus = all[index];
        edit.then([](Dialog& front) { press(panel(page(front)), IDC_ADD_BUTTON); });
        edit.then([&bonus](Dialog& front) {
            press(front, bonus.m_radio);
            bonus.m_enter(panel(front));
            press(front, IDOK);
        });
        bonuses.push_back(bonus.m_bonus);
    }
    edit.then([count = bonuses.size()](Dialog& front) {
        checkEqual(static_cast<size_t>(choicesOf(front).count()), count, "every bonus is in the list");
        checkEqual(panel(page(front)).control(IDC_ADD_BUTTON).isUsable(), count < kMaxStartingChoices, "three are the most");
    });
    // What was added can be edited again: with nothing changed it stays.
    edit.then([](Dialog& front) {
        choicesOf(front).choose(0);
        choicesOf(front).doubleClick();
    });
    edit.then([](Dialog& front) { press(front, IDOK); });
    edit.m_expected.setScenarioStartingOptions(
        edit.m_scenario, std::auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsBonus(player, bonuses)));
}

// The first player that a person can play, with a main town of a known type.
i32 findPlayerWithTown(const TScenario& scenario)
{
    for (i32 player = 0; player < kNumPlayers; ++player) {
        const TCampaignScenarioMap::TPlayerInfo& info = scenario.getMap()->getPlayer(player);
        if (info.isHumanPlayable() && info.getMainTownType() != eTownNeutral)
            return player;
    }
    return -1;
}

i32 findHumanPlayer(const TScenario& scenario)
{
    i32 player = 0;
    while (!scenario.getMap()->getPlayer(player).isHumanPlayable())
        ++player;
    return player;
}

// A choice of the heroes of the first scenario that must be won before.
bool editCrossoverChoices(TEdit edit)
{
    i32 source = 0;
    const i32 count = getNumRegions(edit.m_expected.getMapTraits());
    while (source < count && !edit.m_expected.getBPrerequisite(edit.m_scenario, source))
        ++source;
    if (source == count)
        return false;
    const i32 player = findHumanPlayer(edit.expected());
    edit.then([](Dialog& front) {
        turnTo(front, ePageStartingOptions);
        press(page(front), IDC_CROSSOVER_OPTIONS_RADIO);
        clearChoices(front);
        press(panel(page(front)), IDC_ADD_BUTTON);
    });
    edit.then([source, player](Dialog& front) {
        chooseData(front, IDC_SCENARIO_COMBO, source);
        chooseData(front, IDC_PLAYER_COMBO, player);
        press(front, IDOK);
    });
    std::vector<TScenarioOptionsCrossoverScenario::TChoice> choices;
    choices.push_back(TScenarioOptionsCrossoverScenario::TChoice(source, player));
    edit.m_expected.setScenarioStartingOptions(
        edit.m_scenario, std::auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsCrossoverScenario(choices)));
    return true;
}

// A random hero, and then one of the map's in his place.
bool editStartingHeroes(TEdit edit)
{
    const TCampaignScenarioMap& map = *edit.expected().getMap();
    i32 player = 0;
    while (player < kNumPlayers
           && !(map.getPlayer(player).isHumanPlayable()
                && (map.getPlayer(player).getBGenerateHeroAtMainTown() || map.getPlayer(player).getBHasRandomHero())))
        ++player;
    if (player == kNumPlayers || map.getHeroes().none())
        return false;
    i32 hero = 0;
    while (!map.getHeroes()[hero])
        ++hero;
    edit.then([](Dialog& front) {
        turnTo(front, ePageStartingOptions);
        press(page(front), IDC_STARTING_HERO_OPTIONS_RADIO);
        clearChoices(front);
        press(panel(page(front)), IDC_ADD_BUTTON);
    });
    edit.then([](Dialog& front) {
        checkEqual(front.get<Combo>(IDC_HERO_COMBO).text(), kRandomHeroStr, "a new choice is a random hero");
        press(front, IDOK);
    });
    edit.then([](Dialog& front) {
        choicesOf(front).choose(0);
        press(panel(page(front)), IDC_EDIT_BUTTON);
    });
    edit.then([hero, player](Dialog& front) {
        chooseData(front, IDC_HERO_COMBO, hero);
        chooseData(front, IDC_PLAYER_COMBO, player);
        press(front, IDOK);
    });
    std::vector<TScenarioOptionsStartingHero::TChoice> choices;
    choices.push_back(TScenarioOptionsStartingHero::TChoice(hero, player));
    edit.m_expected.setScenarioStartingOptions(
        edit.m_scenario, std::auto_ptr<TScenarioStartingOptions>(new TScenarioOptionsStartingHero(choices)));
    return true;
}

void editCampaignProps(Script& script, TCampaignDoc& doc, TCampaign& expected, i32 button)
{
    const bool bChoice = expected.getBDifficultyChoice();
    script.then([button, bChoice](Dialog& front) {
        type(front, IDC_CAMPAIGN_NAME_EDIT, "The Long Way Home");
        type(front, IDC_CAMPAIGN_DESCRIPTION_EDIT, "Over hills\r\nand far away.");
        checkEqual(front.get<Button>(IDC_DIFFICULTY_CHOICE_CHECK).check() != 0, bChoice, "the choice of the difficulty");
        press(front, IDC_DIFFICULTY_CHOICE_CHECK);
        chooseData(front, IDC_MUSIC_COMBO, 11);
        press(front, IDC_SHADOW_OF_DEATH_RADIO);
        press(front, button);
    });
    expected.setName("The Long Way Home");
    expected.setDescription("Over hills\r\nand far away.");
    expected.setBDifficultyChoice(!bChoice);
    expected.setMusic(11);
    TCampaignPropsDlg props(&doc);
    checkEqual(props.run(), button, "the campaign's properties close");
}

void runSheet(Script& script, TCampaignDoc& doc, i32 scenario, i32 button)
{
    script.then([button](Dialog& front) { press(front, button); });
    TScenarioPropsSheet sheet(&doc, scenario);
    checkEqual(sheet.run(), button, "the scenario's properties close");
    checkEqual(sheet.wasModified(), button == IDOK, "they say whether something changed");
}

// Every edit in every scenario with a map. With Cancel none of them stays.
void editCampaign(const TOpenCampaign& shipped, i32 button, std::map<std::string, i32>& counts)
{
    const auto path = g_workFolder + "/campaign.h3c";
    writeBytes(path, shipped.m_data);
    Script script;
    const Desktop desktop(script, kCampaignEditorResources);
    CampaignEditorSettings settings("test.toml");
    TRecentFiles recentFiles(settings);
    TCampaignDoc doc(&recentFiles);
    doc.OnOpenDocument(path);
    TCampaign expected = shipped.m_campaign;
    const std::vector<TBonusEdit> bonuses = makeBonusEdits();
    editCampaignProps(script, doc, expected, button);
    for (i32 scenario = 0; scenario < getNumRegions(expected.getMapTraits()); ++scenario) {
        if (expected.getScenario(scenario).getMap() == NULL)
            continue;
        // After Cancel the next edit begins with the original again.
        if (button == IDCANCEL)
            expected = shipped.m_campaign;
        const TEdit edit{ script, expected, scenario };
        const bool hadPrologue = expected.getScenario(scenario).getPrologue() != NULL;
        const bool hadEpilogue = expected.getScenario(scenario).getEpilogue() != NULL;
        editGeneralPage(edit);
        editPrologue(edit, ePagePrologue, hadPrologue);
        expected.modifyScenario(scenario).setPrologue(newPrologue());
        if (hadEpilogue) {
            removePrologue(edit, ePageEpilogue);
            expected.modifyScenario(scenario).removeEpilogue();
        } else {
            editPrologue(edit, ePageEpilogue, false);
            expected.modifyScenario(scenario).setEpilogue(newPrologue());
        }
        editCrossover(edit);
        const i32 player = findPlayerWithTown(expected.getScenario(scenario));
        if (player != -1)
            editBonuses(edit, player, bonuses, 0);
        runSheet(script, doc, scenario, button);
        ++counts["scenarios"];
        ++counts[hadPrologue ? "changed prologues" : "new prologues"];
        ++counts[hadEpilogue ? "removed epilogues" : "new epilogues"];
        if (player != -1) {
            for (size_t first = kMaxStartingChoices; first < bonuses.size(); first += kMaxStartingChoices) {
                if (button == IDCANCEL)
                    expected = shipped.m_campaign;
                editBonuses(edit, player, bonuses, first);
                runSheet(script, doc, scenario, button);
            }
            ++counts["scenarios with bonuses"];
        }
        if (button == IDCANCEL)
            expected = shipped.m_campaign;
        if (editCrossoverChoices(edit)) {
            runSheet(script, doc, scenario, button);
            ++counts["crossover choices"];
        }
        if (button == IDCANCEL)
            expected = shipped.m_campaign;
        if (editStartingHeroes(edit)) {
            runSheet(script, doc, scenario, button);
            ++counts["starting heroes"];
        }
        // Last, because it can take a crossover choice away.
        if (button == IDCANCEL)
            expected = shipped.m_campaign;
        const std::string unchanged = save(expected, eCampaignVersionShadowOfDeath);
        editPrerequisites(edit);
        if (save(expected, eCampaignVersionShadowOfDeath) != unchanged) {
            runSheet(script, doc, scenario, button);
            ++counts["scenarios with other prerequisites"];
        }
    }
    check(script.isDone(), shipped.m_name + ": every step was taken");
    if (button == IDCANCEL) {
        check(!doc.IsModified(), shipped.m_name + " is not modified after Cancel");
        checkEqual(doc.getVersion(), shipped.m_version, shipped.m_name + " has its version after Cancel");
        checkSame(shipped.m_name, shipped.m_data, save(*doc.getCampaign(), doc.getVersion()));
        return;
    }
    checkEqual(doc.getVersion(), i32{ eCampaignVersionShadowOfDeath }, "the campaign is for The Shadow of Death now");
    check(doc.OnSaveDocument(path), "the campaign is saved");
    const TLoadedCampaign loaded = loadCampaignFile(path);
    checkSame(shipped.m_name, save(expected, doc.getVersion()), save(loaded.first, loaded.second));
}

void testRecentFiles()
{
    CampaignEditorSettings settings("recent-test.toml");
    std::vector<utf8::Text> paths = { "", utf8::Text::fromBytes(std::string(4096, 'a')), "one.h3c", "two.h3c", "three.h3c" };
    settings.recentFiles.set(paths);
    paths.resize(TRecentFiles::kMaxFiles);
    TRecentFiles recent(settings);
    check(recent.getFiles() == paths, "only the file count limits the recent list");

    recent.add("Maps/Café.h3c");
    CampaignEditorSettings next("recent-test.toml");
    check(next.recentFiles.get() == recent.getFiles() && recent.getFiles().front() == "Maps/Café.h3c",
          "the UTF-8 path is remembered with exactly its original spelling");
}

void testEdits(const std::string& dataFolder)
{
    for (const i32 button : { IDOK, IDCANCEL }) {
        std::map<std::string, i32> counts;
        for (const TOpenCampaign& shipped : openShippedCampaigns(dataFolder))
            try {
                editCampaign(shipped, button, counts);
            } catch (const std::exception& error) {
                check(false, shipped.m_name + ": " + error.what());
            }
        printf("%s:", button == IDOK ? "OK" : "Cancel");
        for (const auto& [name, count] : counts) {
            printf(" %d %s,", count, name.c_str());
            check(count > 0, "there are " + name);
        }
        printf(" done\n");
    }
}

// --- Commands ------------------------------------------------------------------------

// A pixel of a region on the map, found by its tip.
std::optional<Point> findRegion(const TCampaignMapWnd& map, const utf8::Text& name)
{
    for (i32 y = 0; y < map.getPicture().GetHeight(); y += 3)
        for (i32 x = 0; x < map.getPicture().GetWidth(); x += 3) {
            const auto tip = map.getTip({ x, y });
            if (tip.size() >= name.size() && tip.substr(tip.size() - name.size()) == name)
                return Point{ x, y };
        }
    return std::nullopt;
}

std::string pixelsOf(const TCampaignMapWnd& map)
{
    const Bitmap16Bit& picture = map.getPicture();
    return { reinterpret_cast<const char*>(picture.GetMap(0, 0)), static_cast<size_t>(picture.GetPitch()) * picture.GetHeight() };
}

void testCommands(const std::string& dataFolder)
{
    const auto maps = platform::gamePathOf(utf8::Text::fromBytes(platform::host::userRoot())) + "/Maps/";
    const auto fileInMaps = [&maps](utf8::View name) { return std::filesystem::u8path(platform::systemPathOf(maps + name).bytes()); };
    const auto gem = g_workFolder + "/Gem.h3c";
    const auto wrong = g_workFolder + "/wrong.h3c";
    std::string gemData;
    for (const TShippedCampaign& shipped : readShippedCampaigns(dataFolder))
        if (shipped.m_name == "H3bitmap.lod/Gem.h3c")
            gemData = shipped.m_data;
    writeBytes(gem, gemData);
    writeBytes(wrong, "This is no campaign.");

    Script script;
    const Desktop desktop(script, kCampaignEditorResources);
    const TEditorPictures pictures;
    TCampaignEditorApp app(pictures);
    TCampaignDoc& doc = app.getDocument();
    TMainFrame& frame = app.getMainFrame();
    TCampaignMapWnd& map = frame.getView().getMapWnd();
    // A command without a dialog, or the first step of one with some.
    const auto command = [&](i32 id) {
        script.thenDesktop([&frame, id](Desktop&) { check(frame.command(id), "command " + std::to_string(id)); });
    };
    const auto then = [&](std::function<void()> step) { script.thenDesktop([step = std::move(step)](Desktop&) { step(); }); };
    const auto appTitle = " - " + kAppTitleStr;

    then([&] {
        checkEqual(frame.title(), "Untitled" + appTitle, "a new campaign has no name");
        check(!frame.toolbars().front()->pictures().pixels.empty(), "the tool bar has pictures");
        checkEqual(frame.tip(ID_FILE_SAVE), "Save Campaign", "and tips");
        checkEqual(frame.prompt(ID_FILE_SAVE), "Save the current campaign", "the status bar tells more");
        checkEqual(map.getPicture().GetWidth() * 1000 + map.getPicture().GetHeight(), 456600, "the map has its size");
        check(!frame.state(ID_FILE_MRU_FILE1).enabled && frame.state(ID_FILE_MRU_FILE1 + 1).hidden, "no recent files");
    });

    // --- A new campaign, saved under a name without its extension
    command(ID_FILE_NEW);
    script.then([](Dialog& front) {
        List& list = front.get<List>(IDC_MAP_LIST);
        const i32 all = list.count();
        press(front, IDC_ARMAGEDDONS_BLADE_RADIO);
        check(list.count() < all, "Armageddon's Blade has fewer maps");
        press(front, IDC_SHADOW_OF_DEATH_RADIO);
        checkEqual(list.count(), all, "The Shadow of Death has them all");
        press(front, IDC_ARMAGEDDONS_BLADE_RADIO);
        chooseData(front, IDC_MAP_LIST, 5);
        list.doubleClick();
    });
    then([&] {
        checkEqual(doc.getCampaign()->getType(), 5, "the new campaign is on the chosen map");
        checkEqual(doc.getVersion(), i32{ eCampaignVersionArmageddonsBlade }, "and for the chosen game");
    });
    command(ID_CAMPAIGN_PROPERTIES);
    script.then([](Dialog& front) {
        type(front, IDC_CAMPAIGN_NAME_EDIT, "Mine");
        press(front, IDOK);
    });
    then([&] { check(doc.IsModified(), "the campaign has changed"); });
    command(ID_FILE_SAVE);
    answerFile(script, "Mine");
    then([&] {
        check(platform::fileExists((maps + "Mine.h3c").c_str()), "it lies in the player's Maps, with its extension");
        checkEqual(frame.title(), "Mine.h3c" + appTitle, "its name is in the title");
        checkEqual(frame.state(ID_FILE_MRU_FILE1).text, "&1 Mine.h3c", "and among the recent files");
        check(!doc.IsModified(), "it is saved");
        std::filesystem::permissions(fileInMaps("Mine.h3c"), std::filesystem::perms::owner_read);
    });
    command(ID_FILE_SAVE);
    script.then([](Dialog& front) { press(front, IDCANCEL); });
    then([&] {
        std::filesystem::permissions(fileInMaps("Mine.h3c"),
                                     std::filesystem::perms::owner_read | std::filesystem::perms::owner_write);
        std::filesystem::rename(fileInMaps("Mine.h3c"), fileInMaps("Moved.h3c"));
    });
    command(ID_FILE_SAVE);
    script.then([](Dialog& front) { press(front, IDCANCEL); });
    then([&] {
        check(!platform::fileExists((maps + "Mine.h3c").c_str()), "Save asks for another file than one that is gone");
        std::filesystem::rename(fileInMaps("Moved.h3c"), fileInMaps("Mine.h3c"));
    });

    // --- A region with a map, by a click and a double click on the picture
    then([&] {
        const utf8::Text name = doc.getCampaign()->getMapTraits().m_akRegionTraits[1].m_name;
        const std::optional<Point> pixel = findRegion(map, name);
        check(pixel.has_value(), "a tip names the region");
        const std::string before = pixelsOf(map);
        // In a window that is too low the map is scrolled.
        frame.placeContents({ 0, 0, 800, 300 });
        map.scroll(Axis::Down, ScrollStep::To, pixel->y);
        map.movePointer(map.getPlace(*pixel), true);
        check(map.pointer().y < 300 && map.pointer().x > pixel->x, "the map lies in the middle, and scrolls");
        map.pressButton(MouseButton::Left);
        checkEqual(map.getSelectedScenario(), 1, "a click selects it");
        check(pixelsOf(map) != before, "which the picture shows");
        checkEqual(frame.statusBar().panes()[1].text, name, "and the status bar");
        checkEqual(map.tip(), name, "the tip names it");
        map.doubleClick();
        check(doc.IsModified(), "the double click opened its properties");
        check(map.getTip(*pixel) != name, "the tip has the map's name too");
    });
    script.then([](Dialog& front) {
        check(page(front).control(IDC_IMPORT_BUTTON).isUsable() && !page(front).control(IDC_MESSAGE_EDIT).isUsable(),
              "without a map there is only one to import");
        press(page(front), IDC_IMPORT_BUTTON);
    });
    answerFile(script, utf8::Text::fromBytes(platform::host::dataRoot()) + "/Maps/no such map.h3m");
    answer(script, IDOK, "cannot be found");
    answerFile(script, utf8::Text::fromBytes(platform::host::dataRoot()) + "/Maps/Arrogance.h3m");
    answer(script, IDOK, "\"Arrogance.h3m\" has an invalid format version");
    script.then([](Dialog& front) { press(page(front), IDC_IMPORT_BUTTON); });
    answerFile(script, utf8::Text::fromBytes(platform::host::dataRoot()) + "/Maps/Brave New World.h3m");
    script.then([](Dialog& front) {
        checkEqual(page(front).control(IDC_MAP_FILE_STATIC).text(), "Brave New World.h3m", "the map is there");
        check(page(front).control(IDC_MESSAGE_EDIT).isUsable(), "and can be described");
        type(page(front), IDC_MESSAGE_EDIT, "A place of its own");
        press(page(front), IDC_REFRESH_BUTTON);
    });
    answerFile(script, utf8::Text::fromBytes(platform::host::dataRoot()) + "/Maps/Dawn of War.h3m");
    script.then([](Dialog& front) {
        checkEqual(page(front).control(IDC_MAP_FILE_STATIC).text(), "Dawn of War.h3m", "another map in its place");
        press(page(front), IDC_REMOVE_BUTTON);
        checkEqual(page(front).control(IDC_MAP_FILE_STATIC).text(), kNoneStr, "and none again");
        press(page(front), IDC_IMPORT_BUTTON);
    });
    answerFile(script, utf8::Text::fromBytes(platform::host::dataRoot()) + "/Maps/Brave New World.h3m");
    script.then([](Dialog& front) {
        press(page(front), IDC_EXPORT_BUTTON);
    });
    answerFile(script, g_workFolder + "/exported.h3m");
    script.then([](Dialog& front) { press(front, IDOK); });

    // --- The maps and the texts of the campaign, out and in. The campaign lies
    // in the player's Maps, and its map only in the installed game's.
    then([&] {
        check(!platform::fileExists((maps + "Brave New World.h3m").c_str()), "the player has no map of that name");
        doc.SetModifiedFlag(false);
    });
    command(ID_FILE_REFRESH_SCENARIO_MAPS);
    then([&] { check(doc.IsModified(), "a map is read again from the installed game"); });
    command(ID_FILE_EXPORT_SCENARIO_MAPS);
    then([&] {
        const std::string original = readBytes(platform::gamePathOf(utf8::Text::fromBytes(platform::host::dataRoot())) + "/Maps/Brave New World.h3m");
        check(readBytes(maps + "Brave New World.h3m") == original, "the campaign's map is the file as it was");
        check(readBytes(g_workFolder + "/exported.h3m") == original, "as the one from the dialog");
    });
    command(ID_FILE_EXPORT_SCENARIO_MAPS);
    answer(script, IDNO, "Brave New World.h3m already exists");
    command(ID_FILE_REFRESH_SCENARIO_MAPS);
    command(ID_FILE_EXPORT_TEXT);
    answerFile(script, g_workFolder + "/texts.txt");
    then([&] {
        std::string text = readBytes(g_workFolder + "/texts.txt");
        text.replace(text.find("Mine"), 4, "Yours");
        writeBytes(g_workFolder + "/texts.txt", text);
    });
    command(ID_FILE_IMPORT_TEXT);
    answerFile(script, g_workFolder + "/texts.txt");
    answer(script, IDOK, "Successfully imported");
    then([&] { checkEqual(doc.getCampaign()->getName(), "Yours", "a text of the file is in the campaign"); });
    command(ID_FILE_IMPORT_TEXT);
    answerFile(script, wrong);
    answer(script, IDOK, "Unable to import");

    // --- Other campaigns, with the question about this one
    command(ID_FILE_OPEN);
    answerFile(script, gem);
    answer(script, IDCANCEL, "Save changes to");
    if (!HOMM3_FIX_BUGS)
        answer(script, IDCANCEL, "Save changes to");
    then([&] { checkEqual(frame.title(), "Mine.h3c" + appTitle, "Cancel, twice, keeps the campaign"); });
    then([&] { frame.onFileDropped(g_workFolder + "/none.h3c"); });
    answer(script, IDNO, "Save changes to");
    answer(script, IDOK, "none.h3c");
    if (!HOMM3_FIX_BUGS)
        answer(script, IDCANCEL, "Save changes to");
    then([&] { check(frame.title() == "Mine.h3c" + appTitle && doc.IsModified(), "a file that is not there leaves it, too"); });
    command(ID_FILE_OPEN);
    answerFile(script, gem);
    answer(script, IDYES, "Save changes to");
    then([&] {
        checkEqual(loadCampaignFile(maps + "Mine.h3c").first.getName(), "Yours", "Yes saves it");
        checkEqual(frame.title(), "Gem.h3c" + appTitle, "and opens the other");
        checkEqual(frame.state(ID_FILE_MRU_FILE1 + 1).text.substr(0, 3), "&2 ", "two recent files");
        checkEqual(map.getSelectedScenario(), 0, "the map is new, too");
    });
    command(ID_FILE_SAVE_AS);
    answerFile(script, "Mine");
    then([&] { check(platform::fileExists((g_workFolder + "/Mine.h3c").c_str()), "Save As begins in the campaign's folder"); });
    command(ID_FILE_SAVE_AS);
    answerFile(script, gem);
    answer(script, IDYES, "already exists");
    then([&] { check(readBytes(gem) == gemData, "a campaign that nobody changed is saved as it was"); });
    command(ID_FILE_MRU_FILE1 + 2);
    then([&] {
        checkEqual(doc.getCampaign()->getName(), "Yours", "a recent file opens");
        checkEqual(frame.state(ID_FILE_MRU_FILE1).text, "&1 Mine.h3c", "and is the first one now");
    });
    command(ID_FILE_OPEN);
    answerFile(script, wrong);
    answer(script, IDOK, "Invalid campaign file version!");
    then([&] {
        checkEqual(frame.title(), (HOMM3_FIX_BUGS ? utf8::View("Mine.h3c") : utf8::View("Untitled")) + appTitle, "what is open after a file that is none");
    });
    then([&] { frame.onFileDropped(gem); });
    then([&] { checkEqual(frame.title(), "Gem.h3c" + appTitle, "a file can be dropped on the window"); });
    then([&] {
        doc.SetModifiedFlag();
        std::string shouted = gem.bytes();
        std::transform(shouted.begin(), shouted.end(), shouted.begin(), [](unsigned char letter) { return std::toupper(letter); });
        frame.onFileDropped(utf8::Text::fromBytes(shouted));
    });
    then([&] { check(frame.title() == "Gem.h3c" + appTitle && doc.IsModified(), "the open file in other letters stays open"); });

    // --- The rest of the menus, and the end
    command(ID_APP_ABOUT);
    script.then([](Dialog& front) {
        checkEqual(front.control(IDC_ABOUT_VERSION_STATIC).text(), "Version 3.00", "the version of the original");
        press(front, IDOK);
    });
    then([&] { doc.SetModifiedFlag(); });
    command(ID_APP_EXIT);
    answer(script, IDCANCEL, "Save changes to");
    command(ID_APP_EXIT);
    answer(script, IDNO, "Save changes to");
    app.Run();
    check(script.isDone(), "every step was taken");
    CampaignEditorSettings nextStart("campaign-editor.toml");
    checkEqual(TRecentFiles(nextStart).getFiles().size(),
               size_t{ 3 }, "the next start knows the recent files");
}

// The imported campaign names its scenario in Russian.
void testRussian()
{
    const auto maps = platform::gamePathOf(platform::playersFolder("Maps")) + "/";
    const auto map = maps + "Карта.h3m";
    const auto dataRoot = platform::gamePathOf(utf8::Text::fromBytes(platform::host::dataRoot()));
    writeBytes(map, readBytes(dataRoot + "/Maps/Brave New World.h3m"));
    {
        TCampaign campaign(5);
        campaign.setName("Pohod");
        auto pMap = loadScenarioMap(map, eCampaignVersionArmageddonsBlade);
        pMap->m_fileName = "Karta.h3m";
        campaign.setScenarioMap(1, pMap);
        // Replace the two five-byte names in the unpacked header with
        // their Windows-1251 spellings. Keep the packed map as is.
        std::vector<TMember> members;
        splitMembers(save(campaign, eCampaignVersionArmageddonsBlade), members);
        auto& header = members.front().m_plain;
        header.replace(header.find("Pohod"), 5, "\xCF\xEE\xF5\xEE\xE4");
        header.replace(header.find("Karta.h3m"), 5, "\xCA\xE0\xF0\xF2\xE0");
        writeBytes(maps + "Russian.h3c", header + members.at(1).m_packed);
    }
    Script script;
    const Desktop desktop(script, kCampaignEditorResources);
    TCampaignEditorApp app{ TEditorPictures() };
    TCampaignDoc& doc = app.getDocument();
    app.OpenDocumentFile(maps + "Russian.h3c");
    checkEqual(doc.getCampaign()->getName(), "Поход", "the campaign name is UTF-8");
    script.thenDesktop([&](Desktop&) { app.getMainFrame().command(ID_FILE_REFRESH_SCENARIO_MAPS); });
    script.thenDesktop([&](Desktop&) {
        check(doc.IsModified(), "the map is found and read again");
        checkEqual(doc.getCampaign()->getScenario(1).getMap()->m_fileName, "Карта.h3m", "and has its UTF-8 name");
        app.getMainFrame().close();
    });
    app.Run();
}

}

i32 main(i32 argc, char** argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: homm3_editor_campaign_app unchanged|edits|commands work-folder\n");
        return 2;
    }
    if (platform::host::environment("HOMM3_DATA").empty()) {
        printf("skipped: name an installed game (HOMM3_DATA) to edit its campaigns\n");
        return 77;
    }
    std::filesystem::remove_all(argv[2]);
    std::filesystem::create_directories(argv[2]);
    g_workFolder = platform::gamePathOf(utf8::Text::fromBytes(argv[2]));
    if (!platform::host::startup(platform::host::Program::Editor))
        return 1;
    const TResourceManagerSession resourceManager;
    InitializeTraitsTables();
    const std::string kind = argv[1];
    const std::string dataFolder = platform::gamePathOf(utf8::Text::fromBytes(platform::host::dataRoot())).bytes() + "/Data/";
    if (kind == "unchanged") {
        testUnchanged(dataFolder);
        testForeignValues(dataFolder);
    } else if (kind == "edits") {
        testEdits(dataFolder);
        testRecentFiles();
    } else if (kind == "commands") {
        testCommands(dataFolder);
        testRussian();
    } else {
        check(false, "there is no test " + kind);
    }
    // The checks of shipped_campaigns.h are counted there.
    if (g_failed != 0) {
        printf("%d campaigns failed\n", g_failed);
        return 1;
    }
    return verdict(argv[1]);
}
