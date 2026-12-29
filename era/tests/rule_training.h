namespace RuleTests {

static void warrior(hero& h)
{
    memset(h.SSLevel, 0, sizeof(h.SSLevel));
    h.SSLevel[eSecSkillOffense] = eMasteryExpert;
    h.SSLevel[eSecSkillArchery] = eMasteryBasic;
    h.SSLevel[eSecSkillDefense] = eMasteryBasic;
    h.SSLevel[eSecSkillBattleTactics] = eMasteryBasic;
    h.SSLevel[eSecSkillPathfinding] = eMasteryBasic;
}

static void careers()
{
    install();
    seat(0);
    hero& h = *gpGame->GetHero(THeroID(0));
    h.playerOwner = 0;
    Era::mapComplete();
    h.SSLevel[eSecSkillIntelligence] = eMasteryExpert;
    check(h.GetMaxMana() == h.GetPrimarySkill(ePriSkillKnowledge) * 20,
          "Expert Intelligence with another skill curve can snapshot a hero before career selection");
    warrior(h);
    selection = "Warrior";
    const std::string start = saved();
    check(Era::Rules::training(h) && saved() == start && Era::skillRank(&h, eSecSkillOffense) == 3,
          "34 points cannot qualify for a 35 point career");
    check(h.equip_artifact(eArtifactBadgeOfCourage, eArtifactSlotMisc1), "equip the qualifying badge");
    selection = "Cancel";
    check(Era::Rules::training(h) && saved() == start, "no automatic selection on cancel");
    selection = "Warrior";
    check(Era::Rules::training(h) && saved() != start && Era::skillRank(&h, eSecSkillOffense) == 4 &&
          h.SSLevel[eSecSkillOffense] == 3 && Era::skillRank(&h, eSecSkillArchery) == 1,
          "badge qualifies a warrior and augments only expert skills");
    const std::string promoted = saved();
    h.remove_artifact(eArtifactSlotMisc1);
    check(Era::skillRank(&h, eSecSkillOffense) == 3 && saved() == promoted, "lost eligibility suspends mastery");
    writeState();
    readState();
    check(h.equip_artifact(eArtifactBadgeOfCourage, eArtifactSlotMisc1) &&
          Era::skillRank(&h, eSecSkillOffense) == 4 && saved() == promoted,
          "re-equip after reload to restore the earned rank");
    DeleteFileA("rule-test.gz");
    seat(5);
    check(!Era::Rules::training(h), "another seat cannot change a career");
    hero& ai = *gpGame->GetHero(THeroID(1));
    ai.playerOwner = 5;
    warrior(ai);
    ai.SSLevel[eSecSkillLeadership] = eMasteryExpert;
    Era::startTurn(5);
    check(Era::skillRank(&ai, eSecSkillOffense) == 4, "AI selects from the same authorized career alternatives");
}

static void recruitment()
{
    install();
    seat(0);
    hero& h = *gpGame->GetHero(THeroID(1));
    h.playerOwner = 0;
    h.SSLevel[eSecSkillScouting] = eMasteryBasic;
    h.heroArmy.Initialize();
    h.heroArmy.Add(eCreaturePikeman, 3);
    selection = "Toggle Rogue";
    check(Era::Rules::training(h), "turn off automatic recruitment");
    writeState();
    readState();
    gpGame->day = 2;
    Era::startTurn(0);
    check(h.heroArmy.get_creature_total(eCreatureRogue) == 0, "saved false survives a game load");
    check(Era::Rules::training(h), "resume automatic recruitment");
    gpGame->day = 3;
    Era::startTurn(0);
    check(h.heroArmy.get_creature_total(eCreatureRogue) == 1, "same hero resumes new arrivals");
    DeleteFileA("rule-test.gz");
}

static void thresholds()
{
    seat(5);
    hero& h = *gpGame->GetHero(THeroID(0));
    h.playerOwner = 5;
    gpGame->sMapHeader.m_maxHeroLevel = 0;
    check(h.equip_artifact(eArtifactArmorOfTheDamned, eArtifactSlotTorso), "wear the full suit");
    int stats[4];
    int i;
    for (i = 0; i < 4; ++i)
        stats[i] = h.GetStoredPrimarySkill(i);
    h.Level = 11;
    Era::Rules::gainedLevels(h, 4);
    for (i = 0; i < 4; ++i)
        check(h.GetStoredPrimarySkill(i) == stats[i] + 2, "one level interval crosses two thresholds");
    int total = 0;
    for (i = 0; i < 4; ++i)
        total += h.GetStoredPrimarySkill(i);
    h.experience = hero::GetExperience(14);
    h.Level = 14;
    h.GiveExperience(hero::GetExperience(15) - h.experience, CHECK_LEVEL_NOW, false);
    int now = 0;
    for (i = 0; i < 4; ++i)
        now += h.GetStoredPrimarySkill(i);
    check(h.Level == 15 && now == total + 5, "real level-up adds one native point and four suit points");
    gpGame->sMapHeader.m_maxHeroLevel = 15;
    h.GiveExperience(hero::GetExperience(21), CHECK_LEVEL_NOW, false);
    int capped = 0;
    for (i = 0; i < 4; ++i)
        capped += h.GetStoredPrimarySkill(i);
    check(h.Level == 15 && capped == now, "discarded experience does not cross a threshold");
}
}
