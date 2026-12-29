namespace FixSites {

static void fishingWell()
{
    const type_point p(5, 6, 0);
    int base = Era::tile(p)*8;
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->initialize(eHeroRion);
    who->playerOwner = 5;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman,3,0);
    i32& gold = gpGame->player[5].resources[GOLD];
    i32 previous = gold;
    gold = 1;
    Era::Visit e = {0};
    e.site = 49;
    e.x = p.x;
    e.y = p.y;
    e.hero = who->id;
    e.player = who->playerOwner;
    e.day = e.week = 1;
    e.human = true;
    e.phase = 31;
    e.choice = 1;
    int slot = Era::read(Era::LandmarkState,base+3);
    int chest = Era::read(Era::LandmarkState,base+4);
    Era::store(Era::LandmarkState,base+3,0);
    Era::store(Era::LandmarkState,base+4,6*16384+3);
    Era::VisitResult r = {0};
    check(Era::visitStep(who,e,r) && r.prompt[0] && r.stacks[0].kind==Era::VisitUnitRetrain && r.stacks[0].count==1 &&
          Era::applyVisit(who,e,r) && who->heroArmy.numTroops[0]==1,
          "three Fishing Well darts leave the last Pikeman alive");
    check(!Era::applyVisit(who,e,r) && who->heroArmy.numTroops[0]==1,
          "a second application cannot use the old three-Pikeman quote");
    memset(&r,0,sizeof(r));
    Era::visitStep(who,e,r);
    r.stacks[0].kind = Era::VisitUnitDismiss;
    check(!Era::applyVisit(who,e,r) && who->heroArmy.numTroops[0]==1,
          "a Fishing Well sale cannot empty the army at commit");
    r.stacks[0].kind = Era::VisitUnitUnchanged;
    r.payment.change[GOLD] = -2;
    check(!Era::applyVisit(who,e,r) && gold==1,
          "a Fishing Well debit cannot overdraw the treasury at commit");
    r.payment.change[GOLD] = INT_MIN;
    check(!Era::applyVisit(who,e,r) && gold==1,
          "the largest possible debit is rejected without negating INT_MIN");
    r.payment.change[GOLD] = -1;
    gold = 5;
    check(!Era::applyVisit(who,e,r) && gold==5,
          "a different balance invalidates an otherwise affordable quote");
    r.payment.change[GOLD] = 0;
    check(Era::applyVisit(who,e,r) && gold==5,
          "a step without payment never restores the old balance");
    Era::store(Era::LandmarkState,base+3,slot);
    Era::store(Era::LandmarkState,base+4,chest);
    gold = previous;
    *who = old;
}

static bool step(hero* who, Era::Visit& e, Era::VisitResult& r)
{
    memset(&r,0,sizeof(r));
    return Era::visitStep(who,e,r);
}

static void searchesAndLessons()
{
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->initialize(eHeroRion);
    who->playerOwner = 5;
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreaturePikeman,3,0);
    i32& gold = gpGame->player[5].resources[GOLD];
    i32 previous = gold;
    Era::Visit e = {0};
    Era::VisitResult r = {0};
    e.site = 50;
    e.x = 5;
    e.y = 7;
    e.hero = who->id;
    e.player = who->playerOwner;
    e.day = 8;
    e.week = 2;
    e.human = true;
    e.phase = 7;
    e.choice = 5;
    gold = 100;
    // Flight, Lightning Bolt and Chain Lightning come from the live spell table.
    strcpy(e.query,"lIgHt");
    check(step(who,e,r) && r.action==Era::VisitMenu && r.phase==16 && r.keys[0].id && r.keys[1].id &&
          !r.payment.change[GOLD], "an ambiguous Skull query lists the matching spells before payment");
    e.phase = r.phase;
    memcpy(e.memo,r.memo,sizeof(e.memo));
    e.choice = 0;
    for (int i = 0; i < 9; ++i)
        if (r.keys[i].id == eSpellLightningBolt+1)
            e.choice = i;
    check(!strcmp(r.choices[e.choice],akSpellTraits[eSpellLightningBolt].m_name),
          "the displayed choice has the current spell name");
    e.selection = r.keys[e.choice];
    check(step(who,e,r) && r.action==Era::VisitAsk && r.phase==8 && r.memo[1]==eSpellLightningBolt,
          "the chosen spell still needs a price confirmation");
    e.phase = r.phase;
    memcpy(e.memo,r.memo,sizeof(e.memo));
    // The row of the spell and the answer to the next question are independent.
    e.choice = 0;
    check(step(who,e,r) && !r.payment.change[GOLD] && Era::applyVisit(who,e,r) &&
          gold==100 && !r.state[0] && !r.state[3] && !r.state[4],
          "declining the Skull price preserves both the daily and weekly allowance");
    e.choice = 1;
    check(step(who,e,r) && r.payment.change[GOLD]==-100 && Era::applyVisit(who,e,r) && !gold && r.state[3]==-1,
          "a paid search on an empty map leaves the weekly vision available");
    e.phase = 3;
    e.found = true;
    e.match = 7;
    check(step(who,e,r) && r.phase==4 && Era::applyVisit(who,e,r),
          "the first valid artifact of the week grants the vision");

    who->SetSS(eSecSkillWisdom,eMasteryExpert);
    who->clear_spellbook();
    if (who->IsWieldingArtifact(eArtifactSpellbook))
        who->remove_artifact(eArtifactSlotSpellbook);
    who->AddSpell(eSpellLightningBolt);
    check(who->equip_artifact(type_artifact(eSpellLightningBolt), eArtifactSlotMisc1),
          "equip a scroll already learned without a book");
    e.site = 62;
    e.y = 8;
    e.phase = 13;
    e.found = false;
    memset(e.memo,0,sizeof(e.memo));
    gold = 849;
    check(step(who,e,r) && !r.action && r.artifact<0 && r.tear.slot<0 && Era::applyVisit(who,e,r) &&
          !who->IsWieldingArtifact(eArtifactSpellbook) && gold==849 &&
          who->get_artifact(eArtifactSlotMisc1).spell==eSpellLightningBolt,
          "a known scroll gives no free book and remains equipped");
    check(who->add_to_backpack(type_artifact(eSpellMagicBolt), -1), "pack a new scroll for the School");
    e.human = false;
    e.phase = 17;
    check(step(who,e,r) && r.tear.slot<0 && r.artifact<0 && !r.personal[0] && Era::applyVisit(who,e,r) &&
          gold==849 && who->get_backpack(0).spell==eSpellMagicBolt,
          "a computer pays nothing when a book and scroll together cost too much");
    gold = 850;
    check(who->add_to_backpack(type_artifact(eSpellMagicBolt),-1) && step(who,e,r) &&
          r.spell==eSpellMagicBolt && r.tear.slot==0 && !r.tear.worn,
          "the School chooses the first packed copy of a spell");
    who->clearBackpackSlot(0);
    check(!Era::applyVisit(who,e,r) && gold==850 && !who->IsWieldingArtifact(eArtifactSpellbook) &&
          !who->is_in_spellbook(eSpellMagicBolt) && who->get_backpack(1).spell==eSpellMagicBolt,
          "a missing quoted scroll cannot charge for a book or consume a duplicate");
    check(step(who,e,r) && r.spell==eSpellMagicBolt && r.tear.slot==1 && Era::applyVisit(who,e,r) &&
          who->IsWieldingArtifact(eArtifactSpellbook) && !gold && who->is_in_spellbook(eSpellMagicBolt) &&
          who->get_backpack(1).type==eArtifactNone && who->get_artifact(eArtifactSlotMisc1).spell==eSpellLightningBolt,
          "a computer pays 250 for the book and 600 for the scroll and keeps the known one");
    {
        TGzFile save("state-test.gz","wb6");
        check(Era::saveState(&save),"save a week of searches and the School lesson");
    }
    Era::clearState();
    {
        TGzFile save("state-test.gz","rb");
        check(Era::loadState(&save),"restore a week of searches and the School lesson");
    }
    e.phase = 0;
    check(step(who,e,r) && e.personal[0]==8 && !r.action && !r.prompt[0] && !r.power[2] &&
          !r.power[3] && r.spell<0 && r.skill<0, "the computer cannot repeat a School lesson after loading");
    e.human = true;
    check(step(who,e,r) && !r.action && r.prompt[0],"the human visitor sees the same closed School");
    ++e.day;
    check(step(who,e,r) && r.phase==1,"the visitor can study tomorrow");
    --e.day;
    e.site = 50;
    e.y = 7;
    check(step(who,e,r) && r.phase==5 && e.state[0]==8 && e.state[3]==2 && e.state[4]==(1<<10),
          "save and reload preserve the weekly vision and player five's paid search");
    gold = previous;
    *who = old;
}

} // namespace FixSites

static void checkFixSites()
{
    FixSites::fishingWell();
    FixSites::searchesAndLessons();
}
