// Scripts 77 and 41 both change the price of Wyvern Monarchs in OnEveryDay.
static void reloadCharterPrices()
{
    {
        TGzFile save("charter-prices.gz","wb6");
        check(Era::saveState(&save),"Save the current sale and maturation state");
    }
    TGzFile save("charter-prices.gz","rb");
    check(Era::loadState(&save),"Rebuild prices and health from the saved day");
}

// game::NextPlayer has not picked the first player when it calls newDay.
static void charterDate(int week,int day)
{
    gpGame->week=week;
    gpGame->day=day;
    int previous=giCurPlayer;
    giCurPlayer=kNumPlayers;
    Era::newDay();
    giCurPlayer=previous;
    Era::opensDay();
}

static void checkCharterMaturity()
{
    const int player=giCurPlayer,month=gpGame->month,week=gpGame->week,day=gpGame->day;
    const bool first=gpGame->player[0].isHuman,second=gpGame->player[1].isHuman;
    signed char dead[kNumPlayers];
    memcpy(dead,gpGame->playerDead,sizeof(dead));
    memset(gpGame->playerDead,1,sizeof(dead));
    gpGame->playerDead[0]=gpGame->playerDead[1]=0;
    gpGame->player[0].isHuman=false;
    gpGame->player[1].isHuman=true;
    gpGame->month=gpGame->week=gpGame->day=1;
    giCurPlayer=0;
    const TCreatureTypeTraits& wyvern=akCreatureTypeTraits[eCreatureWyvernMonarch];
    const int cost=wyvern.cost[GOLD],hp=wyvern.hitPoints;
    int& pike=Era::creatureTable[eCreaturePikeman].cost[GOLD];
    int& ballista=Era::creatureTable[eCreatureBallista].cost[GOLD];
    int& tower=Era::creatureTable[eCreatureArrowTower].cost[GOLD];
    Era::startCharter(false);
    Era::charterMorning(0);
    check(Era::activeMapRules()==4 && !Era::charterSale() && wyvern.cost[GOLD]==cost,
          "The discount waits until day two even for the computer");
    gpGame->day=2;
    pike=115;
    ballista=905;
    tower=405;
    Era::charterMorning(0);
    Era::charterMorning(0);
    check(Era::charterSale() && pike==57 && ballista==905 && tower==405,
          "Repeated computer turns halve live gold once and skip war machines and towers");
    Era::charterMorning(1);
    check(!Era::charterSale() && pike==115,"A discount preserves the original odd price");
    pike=117;
    Era::charterMorning(0);
    check(pike==58,"An odd full price rounds down in the sale");
    Era::charterMorning(1);
    check(pike==117,"An unmodified sale restores even the low bit outside multiples of five");
    Era::charterMorning(0);
    pike=63;
    Era::charterMorning(1);
    check(pike==126,"The end of the discount doubles the current cost");

    charterDate(2,7);
    Era::charterMorning(1);
    check(Era::charterSale() && wyvern.cost[GOLD]==cost/2 && wyvern.hitPoints==hp,
          "Humans pay half on the second Sunday");
    charterDate(3,1);
    check(!Era::charterSale() && wyvern.cost[GOLD]==cost+25 && wyvern.hitPoints==hp+20,
          "On day 15 the first human restores the full price before Wyvern maturation");
    Era::charterMorning(0);
    check(wyvern.cost[GOLD]==(cost+25)/2,"The computer pays half of the new cost");
    reloadCharterPrices();
    check(Era::charterSale() && wyvern.cost[GOLD]==(cost+25)/2 && wyvern.hitPoints==hp+20,
          "A saved computer turn keeps the first maturation and the discount");
    Era::charterMorning(1);
    check(wyvern.cost[GOLD]==cost+25,"The next human retains the first increase after loading");
    charterDate(3,7);
    charterDate(4,1);
    giCurPlayer=1;
    Era::charterMorning(1);
    reloadCharterPrices();
    reloadCharterPrices();
    Era::TurnOrder(Era::TurnPhaseDay, -1, true).finish();
    check(!Era::charterSale() && wyvern.cost[GOLD]==cost+50 && wyvern.hitPoints==hp+40,
          "Day 22 maturation applies once across repeated human saves");

    // In solo mode every kingdom can be under computer control, including
    // the first turn of a new week. The two scripts still run in order.
    Era::resetCharter();
    gpGame->day=gpGame->week=1;
    gpGame->player[1].isHuman=false;
    giCurPlayer=0;
    Era::startCharter(false);
    charterDate(2,7);
    charterDate(3,1);
    check(Era::charterSale() && wyvern.cost[GOLD]==(cost+25)/2 && wyvern.hitPoints==hp+20,
          "A computer-only day 15 discounts the mature price immediately");
    gpGame->day=3;
    Era::store(Era::RuleMask,1,1);
    reloadCharterPrices();
    check(Era::charterSale() && wyvern.cost[GOLD]==(cost+25)/2 && wyvern.hitPoints==hp+20,
          "A midweek save with a legacy sale count reconstructs one stage");
    charterDate(3,7);
    charterDate(4,1);
    reloadCharterPrices();
    check(Era::charterSale() && wyvern.cost[GOLD]==(cost+50)/2 && wyvern.hitPoints==hp+40,
          "Both computer-only increases survive a save without doubling health");
    gpGame->player[1].isHuman=true;
    Era::charterMorning(1);
    check(wyvern.cost[GOLD]==cost+50,"A returning human pays the two full maturation increases once");
    giCurPlayer=1;
    reloadCharterPrices();
    check(!Era::charterSale() && wyvern.cost[GOLD]==cost+50 && wyvern.hitPoints==hp+40,
          "The returning human retains the full price after loading");

    gpGame->player[0].isHuman=true;
    charterDate(4,7);
    check(Era::charterSale() && wyvern.cost[GOLD]==(cost+50)/2,
          "A human-only Sunday discounts the mature price");
    ++gpGame->month;
    charterDate(1,1);
    check(!Era::charterSale() && wyvern.cost[GOLD]==cost+50 && wyvern.hitPoints==hp+40,
          "A human-only Monday ends the discount without another maturation");

    Era::resetCharter();
    Era::charterMorning(0);
    check(!Era::charterSale() && wyvern.cost[GOLD]==cost && wyvern.hitPoints==hp,
          "A disabled map rule leaves the original creature table alone");
    memcpy(gpGame->playerDead,dead,sizeof(dead));
    gpGame->player[0].isHuman=first;
    gpGame->player[1].isHuman=second;
    gpGame->month=month;
    gpGame->week=week;
    gpGame->day=day;
    giCurPlayer=player;
}
