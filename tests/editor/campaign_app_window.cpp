// The campaign editor in its window on SDL's dummy screen: the mouse and the
// keys on the campaign map, its tips and menus, and every dialog drawn with
// the data of a campaign.
//
//     homm3_editor_campaign_window work-folder [FOLDER]    pictures go there
//
// HOMM3_DATA names the game, and HOMM3_USER_DATA the player's folder. Without
// a game the test is skipped (exit status 77).
#include <filesystem>

#include "../../src/Platform/Host.h"
#include "../dialogs/Hand.h"
#include "../dialogs/check.h"
#include "shipped_campaigns.h"

#include "CampaignEditor/CampaignEditor.h"
#include "CampaignEditor/CampaignEditorText.h"
#include "CampaignEditor/Resources.h"
#include "CampaignEditor/resource.h"
#include "Platform/File.h"

using namespace dialogs;

namespace {

// The pages of the scenario properties sheet, by their tabs.
const char* const kPages[] = { "general", "prologue", "epilogue", "crossover", "starting_options" };

const struct {
    i32 id;
    const char* name;
} kBonuses[] = {
    { IDC_SPELL_RADIO, "spell" },
    { IDC_CREATURE_RADIO, "creature" },
    { IDC_BUILDING_RADIO, "building" },
    { IDC_ARTIFACT_RADIO, "artifact" },
    { IDC_SPELL_SCROLL_RADIO, "spell_scroll" },
    { IDC_PRIMARY_SKILL_RADIO, "primary_skill" },
    { IDC_SECONDARY_SKILL_RADIO, "secondary_skill" },
    { IDC_RESOURCE_RADIO, "resource" },
};

class WindowTest {
public:
    // scenario is the one whose properties are shown.
    WindowTest(Hand& hand, Desktop& desktop, TCampaignEditorApp& app, i32 scenario)
        : m_hand(hand), m_desktop(desktop), m_app(app), m_map(app.getMainFrame().getView().getMapWnd()), m_scenario(scenario)
    {
    }

    void run()
    {
        useMap();
        useMenus();
        showScenarioProps();
        showOtherDialogs();
        m_hand.then([this] {
            check(!m_app.getDocument().IsModified(), "looking at everything changes nothing");
            SDL_Event event{};
            event.type = SDL_EVENT_QUIT;
            SDL_PushEvent(&event);
        });
        m_app.Run();
        check(m_hand.isDone(), "the close box ends it, after every step");
    }

private:
    Dialog& front()
    {
        if (!m_desktop.front())
            throw std::logic_error("no dialog is open");
        return *m_desktop.front();
    }

    // Turns to a page of the sheet with a click on its tab.
    void clickTab(size_t index)
    {
        for (const Control* control : front().children())
            if (control->kind() == Kind::TabStrip) {
                const Rect tab = static_cast<const TabStrip*>(control)->places()[index];
                m_hand.click(*control, static_cast<float>(tab.x + 10 - control->rect().width / 2),
                             static_cast<float>(tab.y + 10 - control->rect().height / 2));
            }
    }

    Dialog& panel(Dialog& dialog)
    {
        for (Control* control : dialog.children())
            if (control->kind() == Kind::Panel && control->isVisible())
                return static_cast<Dialog&>(*control);
        throw std::logic_error("the dialog shows no panel");
    }

    Dialog& page() { return *static_cast<Sheet&>(front()).activePage(); }

    // Where a pixel of the map is on the window.
    SDL_FPoint placeOf(Point pixel)
    {
        const Rect window = m_hand.placeOf(m_map);
        const Point place = m_map.getPlace(pixel);
        return { static_cast<float>(window.x + m_map.client().x + place.x), static_cast<float>(window.y + m_map.client().y + place.y) };
    }

    // A pixel with the name of a region in its tip.
    SDL_FPoint pixelOf(i32 scenario)
    {
        const utf8::Text name =
            m_app.getDocument().getCampaign()->getMapTraits().m_akRegionTraits[scenario].m_name;
        for (i32 y = 0; y < m_map.getPicture().GetHeight(); y += 4)
            for (i32 x = 0; x < m_map.getPicture().GetWidth(); x += 4)
                if (m_map.getTip({ x, y }).find(name) != std::string::npos)
                    return placeOf({ x, y });
        throw std::logic_error("the map has no region " + name.bytes());
    }

    void useMap()
    {
        m_hand.then([this] {
            m_hand.save("main");
            m_hand.click(pixelOf(m_scenario));
        });
        m_hand.then([this] {
            checkEqual(m_map.getSelectedScenario(), m_scenario, "a click selects a region");
            m_hand.click({ 12, static_cast<float>(placeOf({ 0, 0 }).y + 20) });
        });
        m_hand.then([this] {
            checkEqual(m_map.getSelectedScenario(), m_scenario, "one beside the map does not");
            m_hand.click(pixelOf(0), SDL_BUTTON_RIGHT);
        });
        m_hand.then([this] {
            checkEqual(m_map.getSelectedScenario(), 0, "the right button selects too");
            check(m_desktop.contextMenu() != nullptr, "and opens a menu");
            m_hand.save("context_menu");
            m_hand.key(SDLK_ESCAPE);
        });
        m_hand.then([this] {
            check(m_desktop.contextMenu() == nullptr, "which Escape closes");
            m_hand.point(pixelOf(m_scenario));
            m_hand.doubleClick();
        });
        m_hand.then([this] {
            checkEqual(front().text(), kScenarioPropsSheetCaptionStr, "a double click opens the scenario's properties");
            checkEqual(m_map.getSelectedScenario(), m_scenario, "of the region under it");
            m_hand.key(SDLK_ESCAPE);
        });
        m_hand.then([this] { check(m_desktop.front() == nullptr, "Escape closes them"); });
    }

    void useMenus()
    {
        m_hand.then([this] { m_hand.key(SDLK_F, SDL_KMOD_LALT); });
        m_hand.then([this] {
            m_hand.save("file_menu");
            m_hand.key(SDLK_ESCAPE);
        });
        m_hand.then([this] { m_hand.key(SDLK_RETURN, SDL_KMOD_LCTRL); });
        m_hand.then([this] {
            checkEqual(front().id(), i32{ IDD_CAMPAIGN_PROPS }, "Ctrl+Enter opens the campaign's properties");
            m_hand.save("campaign_props", &front());
            m_hand.click(front().control(IDOK));
        });
        m_hand.then([this] {
            check(m_desktop.front() == nullptr, "OK closes them");
            m_hand.key(SDLK_O, SDL_KMOD_LCTRL);
        });
        m_hand.then([this] {
            check(front().find(IDOK) != nullptr, "Ctrl+O asks for a file");
            m_hand.save("open", &front());
            m_hand.key(SDLK_ESCAPE);
        });
        m_hand.then([this] { m_hand.key(SDLK_N, SDL_KMOD_LCTRL); });
        m_hand.then([this] {
            checkEqual(front().id(), i32{ IDD_NEW_CAMPAIGN }, "Ctrl+N asks for the new campaign's map");
            m_hand.save("new_campaign", &front());
            m_hand.click(front().control(IDCANCEL));
        });
    }

    // Every page of a scenario, and the dialogs of its starting options.
    void showScenarioProps()
    {
        // The Enter key, for the region that is selected.
        m_hand.then([this] { m_hand.key(SDLK_RETURN); });
        for (size_t index = 0; index < std::size(kPages); ++index) {
            m_hand.then([this, index] { clickTab(index); });
            m_hand.then([this, index] {
                const std::vector<Page*>& pages = static_cast<Sheet&>(front()).pages();
                check(&page() == pages[index], std::string("a click turns to the page ") + kPages[index]);
                m_hand.save((std::string("scenario_props_") + kPages[index]).c_str(), &front());
            });
        }
        m_hand.then([this] { m_hand.click(page().control(IDC_BONUS_OPTIONS_RADIO), -200); });
        m_hand.then([this] {
            // The choices of the scenario go when the type changes.
            checkEqual(page().radio(IDC_BONUS_OPTIONS_RADIO), 0, "a click on the bonus options");
            m_hand.click(panel(page()).control(IDC_ADD_BUTTON));
        });
        for (const auto& bonus : kBonuses) {
            m_hand.then([this, &bonus] {
                checkEqual(front().id(), i32{ IDD_EDIT_STARTING_BONUS }, "Add asks for a bonus");
                m_hand.click(front().control(bonus.id), -80);
            });
            m_hand.then([this, &bonus] {
                checkEqual(front().get<Button>(bonus.id).check(), 1, std::string("a click chooses the ") + bonus.name);
                m_hand.save((std::string("starting_bonus_") + bonus.name).c_str(), &front());
            });
        }
        m_hand.then([this] { m_hand.click(front().control(IDOK)); });
        m_hand.then([this] {
            m_hand.save("scenario_props_bonus", &front());
            m_hand.click(page().control(IDC_CROSSOVER_OPTIONS_RADIO), -200);
        });
        m_hand.then([this] {
            m_hand.save("scenario_props_crossover_options", &front());
            m_hand.click(panel(page()).control(IDC_ADD_BUTTON));
        });
        m_hand.then([this] {
            checkEqual(front().id(), i32{ IDD_EDIT_CROSSOVER_SCENARIO_OPTION }, "Add asks for a scenario");
            m_hand.save("crossover_scenario_option", &front());
            m_hand.click(front().control(IDOK));
        });
        m_hand.then([this] {
            m_hand.save("scenario_props_crossover_choice", &front());
            m_hand.click(page().control(IDC_STARTING_HERO_OPTIONS_RADIO), -200);
        });
        m_hand.then([this] {
            m_hand.save("scenario_props_hero_options", &front());
            m_hand.click(panel(page()).control(IDC_ADD_BUTTON));
        });
        m_hand.then([this] {
            checkEqual(front().id(), i32{ IDD_EDIT_STARTING_HERO_OPTION }, "Add asks for a hero");
            m_hand.save("starting_hero_option", &front());
            m_hand.click(front().control(IDOK));
        });
        m_hand.then([this] {
            m_hand.save("scenario_props_hero_choice", &front());
            m_hand.key(SDLK_ESCAPE);
        });
        m_hand.then([this] { check(m_desktop.front() == nullptr, "Escape closes the scenario's properties"); });
    }

    void showOtherDialogs()
    {
        m_hand.then([this] {
            // A handler waits for its dialogs.
            m_app.getMainFrame().command(ID_APP_ABOUT);
        });
        m_hand.then([this] {
            m_hand.save("about", &front());
            m_hand.key(SDLK_RETURN);
        });
        m_hand.then([this] {
            m_app.getDocument().SetModifiedFlag();
            m_app.getDocument().SaveModified();
        });
        m_hand.then([this] {
            m_hand.save("question", &front());
            m_hand.key(SDLK_ESCAPE);
        });
        m_hand.then([this] {
            m_app.getDocument().SetModifiedFlag(false);
            m_hand.point(pixelOf(m_scenario));
        });
        // A tip comes when the pointer has rested for a while.
        for (i32 wait = 0; wait < 6; ++wait)
            m_hand.then([] { SDL_Delay(100); });
        m_hand.then([this] { m_hand.save("tip"); });
    }

    Hand& m_hand;
    Desktop& m_desktop;
    TCampaignEditorApp& m_app;
    TCampaignMapWnd& m_map;
    i32 m_scenario;
};

// A scenario that can have each kind of starting options and of bonuses:
// another one must be won before, and a person can play somebody with a town
// of a known type who starts with a hero. -1 if the campaign has none.
i32 findScenario(const TCampaign& campaign)
{
    for (i32 scenario = 1; scenario < getNumRegions(campaign.getMapTraits()); ++scenario) {
        const TCampaignScenarioMap* pMap = campaign.getScenario(scenario).getMap();
        if (pMap == NULL)
            continue;
        i32 player = 0;
        while (!pMap->getPlayer(player).isHumanPlayable())
            ++player;
        const TCampaignScenarioMap::TPlayerInfo& info = pMap->getPlayer(player);
        for (i32 other = 0; other < getNumRegions(campaign.getMapTraits()); ++other)
            if (campaign.getBPrerequisite(scenario, other) && info.getMainTownType() != eTownNeutral
                && (info.getBGenerateHeroAtMainTown() || info.getBHasRandomHero()))
                return scenario;
    }
    return -1;
}

}

i32 main(i32 argc, char** argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: homm3_editor_campaign_window work-folder [folder for pictures]\n");
        return 2;
    }
    if (platform::host::environment("HOMM3_DATA").empty()) {
        printf("skipped: name an installed game (HOMM3_DATA) to edit its campaigns\n");
        return 77;
    }
    const std::string workFolder = argv[1];
    std::filesystem::remove_all(workFolder);
    std::filesystem::create_directories(workFolder);
    if (!platform::host::startup(platform::host::Program::Editor))
        return 1;
    const TResourceManagerSession resourceManager;
    InitializeTraitsTables();
    const auto path = platform::gamePathOf(utf8::Text::fromBytes(workFolder)) + "/Campaign.h3c";
    i32 scenario = -1;
    for (const TOpenCampaign& shipped : openShippedCampaigns(platform::gamePathOf(utf8::Text::fromBytes(platform::host::dataRoot())).bytes() + "/Data/")) {
        scenario = findScenario(shipped.m_campaign);
        if (scenario != -1) {
            printf("%s, scenario %d\n", shipped.m_name.c_str(), scenario);
            writeBytes(path, shipped.m_data);
            break;
        }
    }
    const std::unique_ptr<WindowPainter> window = openHiddenWindow("Campaign Editor", { 900, 740 });
    Hand hand(*window, argc > 2 ? argv[2] : "");
    Desktop desktop(hand, kCampaignEditorResources);
    const TEditorPictures pictures;
    TCampaignEditorApp app(pictures);
    check(app.OpenDocumentFile(path), "the campaign opens");
    try {
        WindowTest(hand, desktop, app, scenario).run();
    } catch (const std::exception& error) {
        check(false, error.what());
    }
    // The checks of shipped_campaigns.h are counted there.
    if (g_failed != 0) {
        printf("%d campaigns failed\n", g_failed);
        return 1;
    }
    return verdict("window");
}
