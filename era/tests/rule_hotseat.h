namespace RuleTests {

enum HandOff { Stay, DuringMenu, DuringAmount, DuringReview };
static HandOff changeSeat;
static int questions, amounts, reviews;
static std::string balance;
static int passMenu(const char* title, const char* const* options, int n)
{
    ++questions;
    balance = title;
    const int selected = pick(title, options, n);
    if (changeSeat == DuringMenu)
        seat(5);
    return selected;
}

static int passAmount(const char*, const char*, int, int)
{
    ++amounts;
    if (changeSeat == DuringAmount)
        seat(5);
    return quantity;
}

static bool passReview(const std::string& terms)
{
    ++reviews;
    if (changeSeat == DuringReview)
        seat(5);
    return sign(terms);
}

static void localAccounts()
{
    iMPNetProtocol = MP_HOTSEAT;
    gpGame->player[5].isHuman = gpGame->player[5].isLocal = true;
    city(0);
    city(5, 1);
    town& west = gpGame->townPool[0];
    town& east = gpGame->townPool[1];
    i32& red = gpGame->player[0].resources[GOLD];
    i32& brown = gpGame->player[5].resources[GOLD];
    red = brown = 0;
    Headless::replace(Era::choose, passMenu);
    Headless::replace(Era::boundedInput, passAmount);
    Headless::replace(Era::Rules::confirm, passReview);
    seat(0);
    check(gpGame->IsMultiplayer() && !Era::network() && gpGame->IsLocalHuman(0) && gpGame->IsLocalHuman(5),
          "two humans share one screen");
    const std::string start = saved();
    std::vector<Era::Rules::Option> pages;
    for (int i = 0; i < 13; ++i)
        pages.push_back(Era::Rules::Option(0, i, 0, "Other"));
    changeSeat = DuringMenu;
    selection = "More...";
    check(Era::Rules::selectOption("Private statement", pages) < 0 && questions == 1 && giCurPlayer == 5,
          "changing local player must not reveal a second page");
    selection = "Borrow gold";
    quantity = 800;
    for (int step = DuringMenu; step <= DuringReview; ++step) {
        seat(0);
        changeSeat = HandOff(step);
        questions = amounts = reviews = 0;
        Era::Rules::marketplace(west);
        check(giCurPlayer == 5 && questions == 1 && amounts == (step >= DuringAmount ? 1 : 0) &&
              reviews == (step == DuringReview ? 1 : 0) && !red && !brown && start == saved(),
              "a seat change closes the order before the next prompt or settlement");
    }
    changeSeat = Stay;
    seat(0);
    Era::Rules::marketplace(west);
    check(red == 800 && !brown && Headless::heard("outstanding 1000"), "the first local player signs a cash loan");
    const std::string first = saved();
    questions = 0;
    seat(5);
    Era::Rules::marketplace(west);
    check(!questions && saved() == first, "another human cannot open the first player's office");
    quantity = 1600;
    Era::Rules::marketplace(east);
    check(questions == 1 && balance.find("outstanding 1000") == std::string::npos && red == 800 && brown == 1600,
          "the second account opens with its own balance");
    selection = "Cancel";
    Era::Rules::marketplace(east);
    check(balance.find("outstanding 2000") != std::string::npos && balance.find("outstanding 1000") == std::string::npos,
          "show only the second debt while the second player has the screen");
    writeState();
    readState();
    seat(0);
    Era::Rules::marketplace(west);
    check(balance.find("outstanding 1000") != std::string::npos && balance.find("outstanding 2000") == std::string::npos,
          "after restoring, the first receipt still belongs to the first person");
    gpGame->day = 2;
    Era::startTurn(0);
    Era::startTurn(0);
    check(red == 700 && brown == 1600, "bill the first player once");
    const std::string middle = saved();
    writeState();
    readState();
    seat(5);
    check(saved() == middle, "a save between turns retains both schedules");
    Era::startTurn(5);
    seat(0);
    Era::startTurn(0);
    check(red == 700 && brown == 1400, "bill the second player, a restored day cannot debit anyone again");
    DeleteFileA("rule-test.gz");
}
}
