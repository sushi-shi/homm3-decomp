// Observe the replacements for CM:M at the point where they would redraw
// widget 151. An empty replacement clears the line. No call leaves it alone.
namespace UpgradeChecks {
// Exercise a real script and its purchase guard without drawing a town.
// Every offer has a fresh copy so a test can change the live city before OK.
struct Order {
    Era::Listener listener;
    Era::ScreenCommand command;
    Era::ScreenCommandResult result;

    bool offer(town& city, int role, int slot)
    {
        using namespace Era;
        memset(&command, 0, sizeof(command));
        command.screen = TownScreen;
        command.player = giCurPlayer;
        command.device = InputLeft;
        command.enhancements = enhancements();
        command.role = role;
        command.slot = slot;
        command.down = command.heldA = role != TargetButton;
        if (role == TargetButton)
            strcpy(command.button, "gem_town_upgrade_all");
        if (!townOffers(city, command.upgrades))
            return false;
        for (bool more = firstListener(onScreenCommand, listener); more; more = nextListener(listener)) {
            if (strcmp(listener.module, "gem_scripts"))
                continue;
            memset(&result, 0, sizeof(result));
            result.picture = -1;
            return emitOne(listener, command, result) && result.action == RequestUpgrade;
        }
        return false;
    }

    bool apply(town& city)
    {
        townManager screen;
        townManager* previous = gpTownManager;
        gpTownManager = &screen;
        screen.SetTown(&city);
        const bool changed = Era::upgradeUnits(city, listener, command, result);
        gpTownManager = previous;
        return changed;
    }
};

static bool buy(town& city, int role = Era::TargetButton, int slot = -1)
{
    Order order;
    return order.offer(city, role, slot) && order.apply(city);
}

static void cancelAndChange(town& city, int balance)
{
    Order order;
    if (!order.offer(city, Era::TargetButton, -1)) {
        check(false, "quote both armies before declining the upgrade");
        return;
    }
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(order.apply(city) && Headless::said.size() == 1 &&
          gpGame->player[giCurPlayer].resources[GOLD] == balance && city.defenders().armies[0] == eCreaturePikeman,
          "canceling Upgrade All consumes the question without payment");
    const THeroID visitor = city.occupyingHero;
    city.occupyingHero = eHeroNone;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(order.apply(city) && gpGame->player[giCurPlayer].resources[GOLD] == balance &&
          city.defenders().armies[0] == eCreaturePikeman,
          "a changed visitor invalidates the entire original order");
    city.occupyingHero = visitor;
    Headless::silence();
}

static std::vector<std::string> lines;

static void capture(const char* line)
{
    lines.push_back(line);
}

static void prices(town& city)
{
    Headless::replace(Era::townHint,capture);
    heroWindow first(0,0,800,600,heroWindow::BACKDROP);
    heroWindow other(0,0,800,600,heroWindow::BACKDROP);
    Era::upgradeKey(city,&first,115,true);
    check(lines.size()==1 && lines[0].find("{3} ")==0 &&
          lines[0].find(GetArmyName(eCreatureHalberdier,3))!=std::string::npos,
          "A quotes the garrison upgrade even without an upgraded dwelling");
    Era::upgradeKey(city,&first,115,false);
    check(lines.size()==2 && lines[1].empty(),"Releasing A clears the quote in the same window");

    lines.clear();
    Era::upgradeKey(city,&first,TTownScreenWindow::TOWN_BOTTOM_ID,true);
    Era::upgradeHover(city,115);
    Era::upgradeKey(city,&first,115,false);
    check(lines.empty(),"A pressed on the town background ignores later stack hovers");
    Era::upgradeKey(city,&first,0,true);
    Era::upgradeHover(city,115);
    Era::upgradeKey(city,&first,115,false);
    check(lines.empty(),"Item zero leaves the upgrade shortcut inactive");

    Era::upgradeKey(city,&first,TTownScreenWindow::TOWN_NAME_ID,true);
    Era::upgradeHover(city,146);
    Era::upgradeKey(city,&other,146,false);
    check(lines.size()==1 && lines[0].find("{5} ")==0,
          "Moving to the visiting army shows its quote and a different window keeps its own hint");

    lines.clear();
    Era::upgradeKey(city,&first,146,true);
    Era::closeUpgradeHint();
    Era::upgradeHover(city,115);
    Era::upgradeKey(city,&first,115,false);
    check(lines.size()==1,"Closing a town forgets the pressed item and the outstanding quote");
}

static bool hidden(town& city)
{
    lines.clear();
    heroWindow panel(0,0,800,600,heroWindow::BACKDROP);
    Era::upgradeKey(city,&panel,115,true);
    Era::upgradeKey(city,&panel,115,false);
    return lines.empty();
}
}
