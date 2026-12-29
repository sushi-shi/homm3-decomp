// The headless game has no input managers or palette for CompleteDraw.
extern int gbInPollSound;

namespace FindCalendar {

// Finding 16. The daily callbacks of scripts 62, 57 and 50 share the
// random stream. Their order matters even without visiting either school.
static void checkCompanies()
{
    int offers[6];
    int i;
    SRand(703);
    Era::prepareLessons(32);
    Era::drawCompanies();
    Era::prepareLessons(62);
    const int academy = Era::read(Era::LandmarkRoll, 32);
    const int school = Era::read(Era::LandmarkRoll, 62);
    Era::store(Era::LandmarkRoll, 32, 0);
    Era::store(Era::LandmarkRoll, 62, 0);
    for (i = 0; i < 6; ++i) {
        offers[i] = Era::read(Era::OfferedBand, i);
        Era::store(Era::OfferedBand, i, 0);
    }

    SRand(703);
    Era::firstDay();
    bool same = true;
    for (i = 0; i < 6; ++i) {
        same = same && offers[i] > 0 && Era::read(Era::OfferedBand, i) == offers[i];
        for (int j = 0; j < i; ++j)
            same = same && offers[i] != offers[j];
    }
    check(same && Era::read(Era::LandmarkRoll, 32) == academy && Era::read(Era::LandmarkRoll, 62) == school,
          "The first Monday draws six different companies between the Battle Academy and Wizardry lessons");

    // A company has been hired. The other five stay in their rows all week.
    Era::store(Era::OfferedBand, 0, 0);
    gpGame->day = 2;
    Era::newDay();
    same = !Era::read(Era::OfferedBand, 0);
    for (i = 1; i < 6; ++i)
        same = same && Era::read(Era::OfferedBand, i) == offers[i];
    check(same, "Tuesday retains the five offers and the empty first row");
    gpGame->week = 2;
    gpGame->day = 1;
    Era::newDay();
    check(Era::read(Era::OfferedBand, 0) > 0, "The following Monday fills the empty row");
}

// Finding 19. The game has its own lottery for the month. WoG's
// Week of Monsters would hide the result, so leave that option off.
static void checkGuildAndMonths()
{
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    static advManager view;
    advManager* previous = gpAdvManager;
    view.map = &gpGame->worldMap;
    gpAdvManager = &view;
    static unsigned short marks[36 * 36];
    unsigned short* surface = mapExtra;
    mapExtra = marks;
    memset(gpGame->artifactAllocInfo, 0, sizeof(gpGame->artifactAllocInfo));
    memset(gpGame->reservedArtifactInfo, 0, sizeof(gpGame->reservedArtifactInfo));
    gpGame->is_tutorial = false;
    checkCompanies();

    // Keep the map closed during the redraw, with no free monster squares.
    const int shown = bShowIt, polling = gbInPollSound;
    bShowIt = 0;
    gbInPollSound = 1;
    for (int y = 0; y < MAP_HEIGHT; ++y)
        for (int x = 0; x < MAP_WIDTH; ++x)
            gpGame->worldMap.cell(x, y, 0)->Passable = false;
    giWeekType = weekTypeNormal;
    gpGame->day = 7;
    gpGame->week = 4;
    enum { OrdinaryMonth, CreatureMonth, PlagueMonth };
    static const TCreatureType expected[] = {
        eCreatureSerpentFly, eCreatureGriffin, eCreatureCentaur, eCreatureApprenticeGremlin,
        eCreatureHobgoblin, eCreatureGog, eCreatureTroglodyte, eCreatureHarpy,
        eCreaturePrimitiveLizardman, eCreaturePegasus, eCreatureGoblinWolfRider, eCreatureWight
    };
    // Exercise both ends of the normal range, the plague and each of the
    // twelve real creature entries with the engine's own random stream.
    bool seen[15] = {false};
    int covered = 0;
    for (int seed = 1; seed <= 4096 && covered < 15; ++seed) {
        SRand(seed);
        const int roll = Random(1,10);
        if (roll >= 2 && roll < 5)
            continue;
        const int slot = roll == 1 ? 12 : roll == 5 ? 13 : roll == 10 ? 14 : Random(0,11);
        if (seen[slot])
            continue;
        SRand(seed);
        gpGame->PerMonth();
        if (slot < 12)
            check(giMonthType == CreatureMonth && giMonthTypeExtra == expected[slot],
                  "a creature month chooses from exactly twelve named creatures");
        else
            check(giMonthType == (slot == 14 ? PlagueMonth : OrdinaryMonth),
                  "the ten monthly outcomes give five ordinary months and one plague");
        seen[slot] = true;
        ++covered;
    }
    check(covered == 15, "exercise both bounds, every creature month and the plague");
    bShowIt = shown;
    gbInPollSound = polling;
    mapExtra = surface;
    gpAdvManager = previous;
}

// Finding 58. Night events belong to the script's coordinate table.
// A real map event at the same place would block a wandering band.
static void checkNightSquares()
{
    NewfullMap& map = gpGame->worldMap;
    const type_point start(8, 9, 0), step(9, 9, 0);
    Era::NightSite stash = {0, GOLD, 2600, eCreaturePikeman, -1, 21};
    for (int x = 8; x <= 13; ++x) {
        NewmapCell& c = *map.cell(x, 9, 0);
        c.type = NOTHING;
        c.GroundSet = eTerrainGrass;
        c.Passable = true;
        c.IsBlocked = c.is_trigger = false;
    }
    check(Era::plantNight(start, stash) && Era::plantNight(step, stash),
          "Both the weekly placement square and the first step hold hidden night encounters");
    // This fixture rolls 324 of 324, with (8,9) the sole open square.
    // Enable wandering so the same band makes the next day's move.
    gpGame->day = 7;
    checkWeekPlacement();
    const int id = Era::read(Era::WanderingTroops, 0) - 1;
    const int startKey = 8 * Era::tile(start), stepKey = 8 * Era::tile(step);
    check(id == 0 && map.Objects.size() == 1 && gpGame->get_cell(start)->type == MONSTER &&
          Era::read(Era::NightEvents, startKey) == 1 && Era::read(Era::NightEvents, startKey + 2) == 2600,
          "A weekly band can appear over a night event without deleting its reward");
    if (id != 0 || map.Objects.size() != 1)
        return;

    // Restore the open route to the hero, and the template's image while
    // PlaceObject moves the original stack. The map has no other routes.
    CSprite blank("walk", RType_advobj, 32, 32);
    map.Sprites.push_back(&blank);
    for (int col = 9; col <= 13; ++col)
        map.cell(col, 9, 0)->Passable = true;
    hero* target = gpGame->GetHero(eHeroKyrre);
    target->playerOwner = 0;
    target->mapX = 13;
    target->mapY = 9;
    target->mapZ = 0;
    target->obscure_cell();
    gpGame->week = 2;
    gpGame->day = 1;
    Era::planBands();
    Era::pursueBands(0);
    check(map.Objects[id].x == step.x && map.Objects[id].y == step.y &&
          gpGame->get_cell(start)->type != MONSTER && gpGame->get_cell(step)->type == MONSTER &&
          Era::read(Era::NightEvents, stepKey) == 1 && Era::read(Era::NightEvents, stepKey + 2) == 2600,
          "The weekly band takes its first step over the next hidden event and leaves that encounter intact");
    // An ordinary visible EVENT is still excluded.
    map.cell(10, 9, 0)->type = EVENT;
    gpGame->day = 2;
    Era::planBands();
    Era::pursueBands(0);
    check(map.Objects[id].x == step.x && map.Objects[id].y == step.y,
          "An actual adventure map event blocks the next step along the same route");
    target->restore_cell();
    map.Sprites.clear();
}

} // namespace FindCalendar
