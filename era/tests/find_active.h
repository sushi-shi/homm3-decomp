#include "era_dialog.h"
#include "swapmgr.h"
#include "combatwindow.h"

// Stand in for the final paint operations. Use a real stack of windows
// so covering, uncovering and removing a screen change the SN:D recipient.
namespace ActiveScreen {
static std::string calls;

struct Paint {
    void heroes(int, bool draw, bool update) { if (draw && update) calls += 'H'; }
    void towns(int, bool draw, bool update) { if (draw && update) calls += 'T'; }
    void panel(bool force, bool draw, bool update) { if (force && draw && update) calls += 'P'; }
    void locators() { calls += 'L'; }
    void panorama() { calls += 'R'; }
    void update() { calls += 'U'; }
    int redraw() { calls += 'D'; return 0; }
    void effects(TSpellEffectID id, int reset)
    {
        if (id == eSpellEffectNone && !reset)
            calls += 'B';
    }
};

static void heroPage() { calls += 'A'; }

static void expect(const char* sequence, const char* message)
{
    calls.erase();
    Era::refreshDialog();
    check(calls == sequence, message);
}

static void checkScreens()
{
    replaceMember(&TAdventureMapWindow::UpdateHeroLocators, &Paint::heroes);
    replaceMember(&TAdventureMapWindow::UpdateTownLocators, &Paint::towns);
    replaceMember(&advManager::UpdBottomView, &Paint::panel);
    replaceMember(&TTownScreenWindow::UpdateTownLocators, &Paint::locators);
    replaceMember(&townManager::RedrawTownScreen, &Paint::panorama);
    replaceMember(&combatManager::PowEffect, &Paint::effects);
    replaceMember(&swapManager::Update, &Paint::update);
    replaceMember(&swapManager::DrawSwapWin, &Paint::redraw);
    Headless::replace(Era::refreshHero, heroPage);

    TestBattle context;
    combatManager& battle = *context.battle;
    heroWindowManager windows;
    heroWindowManager* previous = gpWindowManager;
    gpWindowManager = &windows;
    heroWindow front(0, 0, 100, 100, 0), covered(0, 0, 50, 50, 0);
    TAdventureMapWindow* oldMap = gpAdvManager->advWindow;
    gpAdvManager->advWindow = reinterpret_cast<TAdventureMapWindow*>(&front);
    expect("", "No window is open for a redraw");
    windows.AddWindow(&front, 0, false);
    expect("HTP", "The map updates both lists before the lower panel");
    windows.AddWindow(&covered, 1, false);
    expect("", "An unrelated dialog covers the map");
    Era::refreshMapLocators();
    check(calls == "HTP", "An explicit UN:R1 reaches the covered map");
    windows.RemoveWindow(&covered);
    expect("HTP", "The uncovered map is active again");
    gpAdvManager->advWindow = NULL;

    town city;
    townManager manager;
    townManager* oldTown = gpTownManager;
    gpTownManager = &manager;
    manager.currTown = &city;
    manager.townWindow = reinterpret_cast<TTownScreenWindow*>(&front);
    expect("LR", "In town the locators change before the panorama");
    manager.townWindow = NULL;
    gpTownManager = oldTown;

    THeroScreenWindow* oldHero = heroWin;
    heroWin = reinterpret_cast<THeroScreenWindow*>(&front);
    expect("A", "The active hero page gets an update");
    heroWin = oldHero;

    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&front);
    battle.IsLocalHuman[0] = true;
    gConfig.QuickCombat = 0;
    expect("B", "A battle processes pending effects without resetting the damage area");
    gConfig.QuickCombat = 1;
    expect("", "Quick combat stays silent");
    battle.mainWindow = NULL;

    swapManager meeting(gpGame->GetHero(THeroID(0)), gpGame->GetHero(THeroID(1)));
    meeting.m_parent = reinterpret_cast<TSwapWindow*>(&front);
    expect("UD", "An exchange updates the two armies before drawing the meeting window");
    meeting.m_parent = NULL;
    windows.RemoveWindow(&front);
    gpAdvManager->advWindow = oldMap;
    gpWindowManager = previous;
}
}
