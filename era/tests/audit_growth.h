namespace GrowthAudit {

// IF:G1 at 5242. Let the usual headless handler confirm the marked row
// when no other radio button was chosen.
static int marked;
static hero* transferred;
static void undeadList(const Era::Box& box, Era::BoxResult& result)
{
    marked = box.start;
    check(box.kind == Era::BoxRadio && box.count == 7 &&
          strstr(box.rows[0], "(default)") && strstr(box.rows[1], "Walking Dead") &&
          strstr(box.rows[2], "Wights") && strstr(box.rows[3], "Vampires") &&
          strstr(box.rows[4], "Liches") && strstr(box.rows[5], "Black Knights") &&
          !strcmp(box.rows[6], "Cancel"), "Necromancy offers the usual creature, five others and Cancel");
    Headless::onRows(box, result);
    if (transferred)
        transferred->playerOwner = 5;
}

static void necromancy()
{
    hero& h = *gpGame->GetHero(eHeroCuthbert);
    h.initialize(eHeroCuthbert);
    h.playerOwner = 0;
    Headless::replace(Era::rowsBox, undeadList);
    Headless::silence();
    Era::setRank(&h, eSecSkillNecromancy, 0);
    check(!Era::chooseUndead(&h) && Headless::said.empty(), "Without Necromancy there is no choice");
    Era::setRank(&h, eSecSkillNecromancy, 3);
    Headless::answers.push_back(2);
    check(Era::chooseUndead(&h) && marked == 0 && h.getNecromancyCreature() == eCreatureZombie,
          "Expert Necromancy starts at the usual creature and can choose Walking Dead");
    check(Era::chooseUndead(&h) && marked == 1 && h.getNecromancyCreature() == eCreatureZombie,
          "Reopening and pressing OK keeps the marked creature");
    Headless::answers.push_back(7);
    check(Era::chooseUndead(&h) && h.getNecromancyCreature() == eCreatureZombie,
          "Cancel preserves an eligible choice");
    Era::setRank(&h, eSecSkillNecromancy, 2);
    Headless::answers.push_back(7);
    check(Era::chooseUndead(&h) && marked == 0 && !Era::careerValue(h.id, Era::NecroTarget),
          "Opening the list clears a lost choice before Cancel");
    Era::setRank(&h, eSecSkillNecromancy, 3);
    check(h.getNecromancyCreature() == eCreatureSkeleton, "Regaining Expert does not restore Walking Dead");
    Headless::answers.push_back(3);
    check(Era::chooseUndead(&h) && !Era::careerValue(h.id, Era::NecroTarget),
          "Choosing Wights below Master returns to the usual creature");
    Era::setRank(&h, eSecSkillNecromancy, 4);
    Headless::answers.push_back(3);
    check(Era::chooseUndead(&h) && h.getNecromancyCreature() == eCreatureWight, "A Master can choose Wights");
    Era::setRank(&h, eSecSkillNecromancy, 3);
    check(h.getNecromancyCreature() == eCreatureSkeleton && !Era::careerValue(h.id, Era::NecroTarget),
          "The battle clears an invalid choice even if the player never opens the list");
    Era::setRank(&h, eSecSkillNecromancy, 5);
    check(h.equip_artifact(eArtifactCloakOfTheUndeadKing, eArtifactSlotAny), "Equip the Cloak of the Undead King");
    Headless::answers.push_back(5);
    check(Era::chooseUndead(&h) && h.getNecromancyCreature() == eCreatureLich &&
          Era::raisingFactor(&h, 0.5f) == 0.25f, "Choosing the cloak's own Liches incurs no extra penalty");
    Headless::answers.push_back(6);
    check(Era::chooseUndead(&h) && marked == 4 && h.getNecromancyCreature() == eCreatureBlackKnight,
          "A Grandmaster can replace the cloak's Liches with Black Knights");
    Headless::answers.push_back(1);
    check(Era::chooseUndead(&h) && marked == 5 && h.getNecromancyCreature() == eCreatureLich &&
          !Era::careerValue(h.id, Era::NecroTarget), "Default restores the cloak's creature");
    transferred = &h;
    Headless::answers.push_back(2);
    check(!Era::chooseUndead(&h) && h.playerOwner == 5 && !Era::careerValue(h.id, Era::NecroTarget),
          "An ownership change while choosing undead discards the old answer");
    transferred = NULL;
    h.playerOwner = 0;
    Headless::replace(Era::rowsBox, Headless::onRows);
}

static void noSelection()
{
    static advManager view;
    playerData* old = gpCurPlayer;
    gpCurPlayer = &gpGame->player[5];
    const THeroID selected = gpCurPlayer->currHero;
    const bool human = gpCurPlayer->isHuman;
    gpCurPlayer->currHero = eHeroNone;
    gpCurPlayer->isHuman = false;
    type_point event(3, 4, 0);
    int stopped = 1, fought = 1;
    check(!view.MoveHero(MAP_DIRECTION_EAST, true, event, &stopped, true, &fought, false) &&
          !stopped && !fought && event == type_point(3, 4, 0),
          "A movement request without a selected hero leaves the event square alone");
    gpCurPlayer->currHero = selected;
    gpCurPlayer->isHuman = human;
    gpCurPlayer = old;
}

// A human accepts the dwelling shown in the offer (7697-7698).
static void nobleVisit()
{
    hero& h = *gpGame->GetHero(eHeroRion);
    h.initialize(eHeroRion);
    h.playerOwner = 0;
    h.Level = 1;
    Era::setRank(&h, eSecSkillNavigation, 1);
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.townType = eTownCastle;
    city.playerOwner = h.playerOwner;
    city.occupyingHero = h.id;
    city.garrisonHero = eHeroNone;
    city.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[CASTLE_FORT_ID] |
                  bitNumber[DWELLING_0_ID] | bitNumber[DWELLING_0_UPG_ID] | bitNumber[DWELLING_1_ID]);
    memset(city.population, 0, sizeof(city.population));
    gpGame->day = 1;
    Era::nobleWeek();
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(Era::nobleGuests(city, HALL_CITY_ID) && Headless::heard("Nobility") &&
          Headless::firstIcon.resource == RES_MONSTER &&
          Headless::firstIcon.qualifier == ((6 << 16) | eCreatureHalberdier),
          "The Nobility offer pictures six Halberdiers from the upgraded dwelling");
    check(!city.population[7] && !Era::nobleGuests(city, HALL_CITY_ID),
          "Declining the offer leaves stock alone and suppresses another hall prompt");
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(Era::nobleGuests(city, CASTLE_FORT_ID) && Headless::answers.empty(),
          "The Fort asks again after a declined offer");
    Era::heroSteps(&h);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::nobleGuests(city, HALL_CITY_ID) && !city.population[0] && city.population[7] == 6 &&
          city.population[1] == 4 && !city.population[8],
          "After a step a human can accept recruits once in each built dwelling");
    Era::heroSteps(&h);
    check(!Era::nobleGuests(city, CASTLE_FORT_ID), "Moving cannot renew an accepted offer");
    gpGame->townPool.clear();
}

static void visits()
{
    Era::careerRates();
    necromancy();
    noSelection();
    nobleVisit();
}

}
