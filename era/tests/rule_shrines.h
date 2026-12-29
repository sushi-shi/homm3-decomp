namespace RuleTests {

static void lesson(hero& h, NewmapCell& shrine, const type_point& p)
{
    asked = false;
    Era::AdventureVisit meet(h, shrine, p, true);
    check(meet.enter() && meet.use(), "a refill cannot replace the spell lesson");
    meet.finish();
    meet.finish();
}

static void shrines()
{
    const bool ready = InitializeAdventureEventText();
    check(ready, "load native shrine text before DispatchEvent");
    if (!ready)
        return;
    advManager* old = installMap();
    install();
    selection = "Restore";
    const type_point p(10, 7, 0), nearby(11, 7, 0);
    NewmapCell& shrine = *gate(p);
    shrine.type = SHRINE1;
    shrine.extraInfo = 0;
    shrine.shrine_info.spell = eSpellMagicBolt;
    hero& student = traveler(0, p);
    student.SetPrimarySkill(ePriSkillKnowledge, 4);
    student.SSLevel[eSecSkillIntelligence] = eMasteryAdvanced;
    const int limit = student.GetMaxMana();
    student.mana = short(limit);
    const std::string start = saved();
    lesson(student, shrine, p);
    check(limit > 40 && !asked && saved() == start, "a full visitor preserves the daily charge");
    student.mana -= 3;
    mutation = Abort;
    lesson(student, shrine, p);
    check(asked && Headless::heard("+3 spell points") && student.mana == limit - 3 && saved() == start,
          "show only the missing mana and keep the charge on refusal");
    mutation = None;
    lesson(student, shrine, p);
    check(asked && student.mana == limit, "use the derived maximum, including Intelligence");
    const std::string used = saved();
    writeState();
    readState();
    hero& other = traveler(5, p);
    other.SetPrimarySkill(ePriSkillKnowledge, 4);
    other.mana = 0;
    if (!other.IsWieldingArtifact(eArtifactSpellbook))
        check(other.equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook), "equip the visiting pupil");
    other.ForgetSpell(eSpellMagicBolt);
    gpCurPlayer->currHero = eHeroNone;
    gpAdvManager->DoAIEvent(&shrine, &other, p);
    check(other.is_in_spellbook(eSpellMagicBolt) && !other.mana && used == saved(),
          "a second visitor still learns the spell after reload but the charge is shared");
    ++gpGame->day;
    i32 price = 0;
    check(Era::Rules::siteValue(price, other, shrine, p) && price > 0 && saved() == used,
          "the computer can value tomorrow's charge without taking it");
    gpAdvManager->DoAIEvent(&shrine, &other, p);
    check(other.mana == 5, "a known first-circle spell leaves the refill available");
    NewmapCell& second = *gate(nearby);
    second.type = SHRINE2;
    second.extraInfo = 0;
    second.shrine_info.spell = eSpellLightningBolt;
    gpAdvManager->DoAIEvent(&second, &other, nearby);
    check(other.mana == 15, "another shrine has a separate ten-point service on the same day");
    Era::Rules::forgetSite(p);
    shrine.type = SHRINE3;
    gpAdvManager->DoAIEvent(&shrine, &other, p);
    check(other.mana == 30, "the third circle has a fifteen-point service");
    DeleteFileA("rule-test.gz");
    gpAdvManager = old;
}

}
