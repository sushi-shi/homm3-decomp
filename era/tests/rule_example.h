namespace RuleTests {

static void observations(hero& h, int count, bool abandon)
{
    TestBattle context;
    combatManager& b = *context.battle;
    board(b);
    b.Heroes[0] = &h;
    b.numArmies[1] = 0;
    b.giNextAction = COMBAT_ACTION_CAST_SPELL;
    Era::Rules::Battle battle;
    const int prior = Era::read(Era::RulePractice, h.id);
    Era::Rules::startRound(1);
    Era::Rules::Order retry(b);
    retry.finish();
    battle.retry();
    for (int i = 1; i <= count; ++i) {
        Era::Rules::startRound(i);
        Era::Rules::Order cast(b);
        cast.finish();
        cast.finish();
    }
    check(Era::read(Era::RulePractice, h.id) == prior, "await the accepted battle");
    if (!abandon) {
        battle.settle();
        battle.settle();
    }
}

static void notebook()
{
    install();
    seat(0);
    hero& h = *mapHero(eHeroSorsha, 0, 1, eSecSkillWisdom, eMasteryAdvanced);
    const int knowledge = h.GetStoredPrimarySkill(ePriSkillKnowledge);
    h.currMobility = 500;
    h.mana = 9;
    selection = "Study";
    const std::string start = saved();
    check(Era::Rules::training(h) && !asked && h.currMobility == 500 && h.mana == 9 &&
          !Era::read(Era::RulePractice, h.id), "study requires both pools");
    h.mana = 50;
    mutation = Abort;
    check(Era::Rules::training(h) && asked && Headless::heard("-10 spell points") &&
          Headless::heard("-100 movement") && Headless::heard("+1 practice") &&
          saved() == start && h.currMobility == 500 && h.mana == 50,
          "review every effect before declining without cost");
    mutation = Day;
    check(Era::Rules::training(h) && h.currMobility == 500 && h.mana == 50 &&
          !Era::read(Era::RulePractice, h.id), "discard a stale study session");
    mutation = None;
    check(Era::Rules::training(h) && h.currMobility == 400 && h.mana == 40 &&
          Era::read(Era::RulePractice, h.id) == 1, "pay for only one lesson");
    observations(h, 6, true);
    check(Era::read(Era::RulePractice, h.id) == 1 && h.GetStoredPrimarySkill(ePriSkillKnowledge) == knowledge,
          "discard all progress from an abandoned attempt");
    observations(h, 3, false);
    check(Era::read(Era::RulePractice, h.id) == 4 && h.GetStoredPrimarySkill(ePriSkillKnowledge) == knowledge,
          "three accepted casts add three points, even after retry");
    writeState();
    readState();
    observations(h, 2, false);
    check(Era::read(Era::RulePractice, h.id) == 6 &&
          h.GetStoredPrimarySkill(ePriSkillKnowledge) == knowledge + 1,
          "cross a graduation threshold with both study and combat");
    writeState();
    readState();
    asked = false;
    check(Era::Rules::training(h) && !asked && h.currMobility == 400 && h.mana == 40,
          "a graduate cannot pay for more training after reload");
    observations(h, 1, false);
    check(Era::read(Era::RulePractice, h.id) == 6 &&
          h.GetStoredPrimarySkill(ePriSkillKnowledge) == knowledge + 1,
          "the stored degree closes the combat path as well");
    hero& other = *mapHero(eHeroRion, 0, 1, eSecSkillWisdom, eMasteryBasic);
    other.mana = 10;
    other.currMobility = 100;
    check(Era::Rules::training(other) && other.mana == 0 && !other.currMobility &&
          Era::read(Era::RulePractice, other.id) == 1, "other heroes can still study");
    DeleteFileA("rule-test.gz");
}

static void shortLessons()
{
    advManager* old = installMap();
    const type_point p(10, 7, 0);
    NewmapCell& site = *gate(p);
    site.type = TRAINING_GROUNDS;
    gpGame->RandomizeEvents();
    hero& h = traveler(5, p);
    h.SSLevel[eSecSkillLearning] = eMasteryAdvanced;
    h.Level = 5;
    check(Era::adventureExperience(h, site, p, true) == 1400, "a ceiling leaves smaller awards unchanged");
    h.Level = 15;
    h.experience = hero::GetExperience(15);
    const int prior = h.experience;
    check(Era::adventureExperience(h, site, p, true) == 2000 &&
          Era::adventureExperience(h, site, p, false) == 2000 && prior == h.experience,
          "a map author's ceiling applies after a separately authored bonus");
    const int expected = int(2000 * h.GetExperienceBonusFactor());
    gpAdvManager->DoAIEvent(&site, &h, p);
    check(expected > 2000 && h.experience == prior + expected && !Era::adventureExperience(h, site, p, true),
          "Learning multiplies the capped award exactly once");
    gpAdvManager->DoAIEvent(&site, &h, p);
    check(h.experience == prior + expected, "the owner of the cap cannot issue another claim");
    gpAdvManager = old;
}

}
