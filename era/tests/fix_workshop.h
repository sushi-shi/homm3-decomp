namespace FixWorkshop {

static void changeMachineCount(TNormalDialogInfo info)
{
    Era::store(Era::MachineStockpile, 3 * eHeroGier, 2);
    Headless::onDialog(info);
}

static void checkDiscard()
{
    giCurPlayer = giThisGamePos = 0;
    hero* lead = gpGame->GetHero(eHeroGier);
    lead->initialize(eHeroGier);
    lead->playerOwner = 0;
    const int slot = eArtifactSlotWarMachine1, key = 3 * lead->id;
    const int ctrl = MESSAGE_MODIFIER_CONTROL;
    check(lead->equip_artifact(eArtifactBallista, eArtifactSlotWarMachine1) &&
          lead->equip_artifact(eArtifactAmmoCart, eArtifactSlotWarMachine2) &&
          lead->equip_artifact(eArtifactFirstAidTent, eArtifactSlotWarMachine3),
          "Equip all three removable machines");
    Era::store(Era::MachineStockpile, key, 1);
    Era::store(Era::MachineLevel, key, 3);
    Headless::silence();
    check(!Era::artifactClick(lead, slot, false, false, 0) &&
          !Era::artifactClick(lead, slot, false, false, ctrl | MESSAGE_MODIFIER_SHIFT) &&
          !Era::artifactClick(lead, slot, false, false, ctrl | MESSAGE_MODIFIER_ALT) &&
          !Era::artifactClick(lead, slot, false, false, ctrl, 1) &&
          !Era::artifactClick(lead, slot, false, true, ctrl) &&
          !Era::artifactClick(lead, eArtifactSlotWarMachine4, false, false, ctrl) && Headless::said.empty(),
          "Only Ctrl and a left press on a hero's removable machine can discard it");
    lead->playerOwner = 1;
    check(!Era::artifactClick(lead, slot, false, false, ctrl) && Headless::said.empty(),
          "A player cannot discard another hero's equipment");
    lead->playerOwner = 0;
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(Era::artifactClick(lead, slot, false, false, ctrl) && Headless::answers.empty() &&
          Headless::heard("Do you wish to destroy the war machine?") &&
          Headless::firstIcon.resource == RES_ARTIFACT && Headless::firstIcon.qualifier == eArtifactBallista &&
          Era::machineAmount(lead, 0) == 2, "Declining leaves both Ballistas in place");

    void (*dialog)(TNormalDialogInfo) = DoNormalDialog;
    Headless::replace(dialog, changeMachineCount);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    const bool consumed = Era::artifactClick(lead, slot, false, false, ctrl);
    Headless::replace(dialog, Headless::onDialog);
    check(consumed && Headless::answers.empty() && Era::machineAmount(lead, 0) == 3 &&
          Era::read(Era::MachineLevel, key) == 3,
          "A third Ballista arriving during the prompt cancels the discard of two");

    // Accept a fresh offer without touching the item on the cursor.
    const type_artifact held = holding_artifact;
    holding_artifact = type_artifact(eArtifactCentaursAxe);
    check(Era::artifactClick(lead, slot, false, false, ctrl) && holding_artifact.type == eArtifactCentaursAxe &&
          !Era::machineAmount(lead, 0) && !Era::read(Era::MachineStockpile, key) &&
          Era::read(Era::MachineLevel, key) == 3 && Era::machineAmount(lead, 1) && Era::machineAmount(lead, 2),
          "The confirmed Ballistas go together and retain their upgrade for the next purchase");
    holding_artifact = held;
    check(!Era::artifactClick(lead, slot, false, false, ctrl) &&
          Era::artifactClick(lead, slot + 1, false, false, ctrl) && !Era::machineAmount(lead, 1) &&
          Headless::firstIcon.qualifier == eArtifactAmmoCart && Era::machineAmount(lead, 2) &&
          Era::artifactClick(lead, slot + 2, false, false, ctrl) && !Era::machineAmount(lead, 2) &&
          Headless::firstIcon.qualifier == eArtifactFirstAidTent,
          "The Cart and Tent use their own slots and pictures and an empty slot has no action");
}

static void setLuck(army& a, int luck)
{
    a.spellInfluence[eSpellFortune] = luck > 0;
    a.spellInfluence[eSpellMisfortune] = luck < 0;
    a.fortuneBonus = luck;
    a.misfortunePenalty = -luck;
    a.SetLuck(NULL, NULL, NULL, NULL, NULL, MAGIC_TERRAIN_INVALID);
}

static void checkPurchase()
{
    hero& who=*gpGame->GetHero(eHeroGier);
    hero original=who;
    who.initialize(eHeroGier);
    who.playerOwner = 0;
    int i;
    for (i=0; i<kNumSecSkills; ++i)
        who.SSLevel[i] = i<11 ? eMasteryExpert : eMasteryNone;
    i32 saved[7];
    for (i=0; i<7; ++i) {
        saved[i] = gpGame->player[0].resources[i];
        gpGame->player[0].resources[i] = i==6 ? 50000 : 100;
    }
    const int key = Era::MachineUpgrades;
    Era::setCareerValue(who.id,key,1);
    check(!WorkshopChecks::buy(&who,0) && gpGame->player[0].resources[6]==50000,
          "The smith charges nothing without the selected machine");
    check(who.equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1) &&
          !WorkshopChecks::buy(&who,0,true) && gpGame->player[0].resources[6]==50000 &&
          Era::careerValue(who.id,key)==1, "A departing visitor leaves the workshop without a charge");
    check(WorkshopChecks::buy(&who,0) && gpGame->player[0].resources[6]==40000 &&
          Era::careerValue(who.id,key)==2, "Eleven skills allow Artificial Glory II");
    check(!WorkshopChecks::buy(&who,0) && gpGame->player[0].resources[6]==40000 &&
          Era::careerValue(who.id,key)==2, "Eleven skills block Artificial Glory III without charging");
    who.SSLevel[10] = eMasteryNone;
    check(WorkshopChecks::buy(&who,0) && gpGame->player[0].resources[6]==20000 &&
          Era::careerValue(who.id,key)==3, "Ten skills allow Artificial Glory III");
    Era::setCareerValue(who.id,key,0);
    who=original;
    for (i=0; i<7; ++i)
        gpGame->player[0].resources[i] = saved[i];
}

static void checkCrippling()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    hero lead;
    lead.initialize(eHeroGier);
    lead.playerOwner = 0;
    Era::setCareerValue(lead.id,Era::MachineUpgrades+2,3);
    battle.Heroes[0] = &lead;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    army& ballista = battle.Armies[0][0];
    army& victim = battle.Armies[1][0];
    ballista.Init(eCreatureBallista,1,&lead,COMBAT_ATTACKER,0,52,1);
    victim.Init(eCreaturePikeman,50,NULL,COMBAT_DEFENDER,0,88,0);
    victim.sMonInfo.speed = 2;
    victim.origHitPoints = victim.sMonInfo.hitPoints = 1;
    victim.sMonInfo.attackSkill = 8;
    victim.sMonInfo.defenseSkill = 0;
    bool blocked = false;
    check(Era::physicalImpact(Era::PhysicalSecondary,ballista,victim,10,true,false,blocked)==10 &&
          victim.sMonInfo.attackSkill==4 && victim.sMonInfo.defenseSkill==0 &&
          victim.sMonInfo.speed==2 && victim.origHitPoints==1 && victim.sMonInfo.hitPoints==1,
          "Crippling Blow reduces Attack without raising low Defense, speed or health");
    victim.Init(eCreaturePikeman,50,NULL,COMBAT_DEFENDER,0,88,0);
    victim.sMonInfo.attackSkill = 8;
    int seed;
    for (seed=0; seed<1000; ++seed) {
        SRand(seed);
        if (SRandom(0,99)>=35)
            break;
    }
    SRand(seed);
    Era::physicalImpact(Era::PhysicalSecondary,ballista,victim,10,true,false,blocked);
    check(victim.sMonInfo.attackSkill==4, "A new target gets the full first-hit chance for Crippling Blow");
    Era::setCareerValue(lead.id,Era::MachineUpgrades+2,0);
    Era::setCareerValue(lead.id,Era::MachineUpgrades+12,3);
    battle.numArmies[1] = 2;
    army& neighbor = battle.Armies[1][1];
    neighbor.Init(eCreaturePikeman,3,NULL,COMBAT_DEFENDER,1,90,1);
    neighbor.origHitPoints = neighbor.sMonInfo.hitPoints = 20;
    neighbor.residualDamage = 0;
    for (int i=0; i<2; ++i)
        Era::physicalImpact(Era::PhysicalSecondary,ballista,victim,10,true,false,blocked);
    check(neighbor.residualDamage==5, "Only the first Inferno reaches the second ring this round");
    Era::battleAction(battle,Era::RoundBegins,NULL);
    Era::physicalImpact(Era::PhysicalSecondary,ballista,victim,10,true,false,blocked);
    check(neighbor.residualDamage==10, "A new round permits another Inferno on this side");
    Era::setCareerValue(lead.id,Era::MachineUpgrades+12,0);
}

static void checkMachineOrders()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    hero lead;
    lead.initialize(eHeroGier);
    lead.playerOwner = 0;
    Era::setCareerValue(lead.id,Era::MachineUpgrades+6,3);
    battle.Heroes[0] = &lead;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    army& tent = battle.Armies[0][0];
    tent.Init(eCreatureFirstAidTent,1,&lead,COMBAT_ATTACKER,0,153,1);
    Era::battleAction(battle,Era::OrderModifiers,&tent,COMBAT_ACTION_FIRST_AID_TENT_CURE,COMBAT_ACTION_FIRST_AID_TENT_CURE);
    tent.Init(eCreatureFirstAidTent,1,&lead,COMBAT_ATTACKER,0,153,1);
    tent.sMonInfo.attributes |= creatureDone;
    Era::battleAction(battle,Era::ActedStack,&tent);
    check(tent.Is(creatureDone), "A replacement Tent cannot take the previous Tent's extra order");
    for (int step=0; step<3; ++step) {
        if (step==2)
            tent.Init(eCreatureFirstAidTent,1,&lead,COMBAT_ATTACKER,0,153,1);
        Era::battleAction(battle,Era::OrderModifiers,&tent,COMBAT_ACTION_FIRST_AID_TENT_CURE,COMBAT_ACTION_FIRST_AID_TENT_CURE);
        tent.sMonInfo.attributes |= creatureDone;
        Era::battleAction(battle,Era::ActedStack,&tent);
        check(bool(tent.Is(creatureDone))==(step==1), "Each new Tent can spend its own extra order once");
    }
    Era::setCareerValue(lead.id,Era::MachineUpgrades+6,0);

    // Herbalism applies to the actual recipient immediately. The next
    // selection consumes the pending pair, even if a slot was reused.
    army& patient = battle.Armies[0][1];
    battle.numArmies[0] = 2;
    patient.Init(eCreaturePikeman,3,&lead,COMBAT_ATTACKER,1,90,1);
    patient.numTroops = 2;
    patient.residualDamage = 0;
    Era::battleAction(battle,Era::ActivateStack,&tent);
    check(!patient.residualDamage, "A quick battle leaves the ally intact");
    gConfig.QuickCombat = 0;
    Era::battleAction(battle,Era::ActivateStack,&tent);
    check(patient.residualDamage==1, "The Tent can treat a depleted stack without a prior wound");
    const char* text = Era::stackDescription(&tent);
    check(text && strstr(text,"Heal capacity left") && !Era::stackDescription(&patient),
          "The same inspection renders a live Tent and leaves a Pikeman's native ability alone");
    const int attack = patient.sMonInfo.attackSkill;
    const int old = Era::stackGeneration(patient);
    const int cure = COMBAT_ACTION_FIRST_AID_TENT_CURE;
    lead.SSLevel[eSecSkillFirstAid] = eMasteryBasic;
    Era::setCareerValue(lead.id,Era::MachineUpgrades+18,3);
    Era::battleAction(battle,Era::OrderModifiers,&tent,cure,cure,90,&patient);
    check(patient.sMonInfo.attackSkill==attack+5, "Herbalism helps before the next stack is selected");
    Era::Listener who;
    bool found = Era::firstListener(Era::onBattleAction,who);
    while (found && strcmp(who.module,"advanced_classes"))
        found = Era::nextListener(who);
    check(found, "Advanced Classes needs an action listener");
    if (found) {
        Era::BattleStack source, target;
        int left[32], right[32];
        Era::BattleMemory cells(who,left,right);
        check(cells.recall(source,target) && source.generation==Era::stackGeneration(tent) &&
              target.generation==old && !cells.recall(source,target),
              "Each pending action belongs to the actual pair and can be consumed only once");
        Era::battleAction(battle,Era::OrderModifiers,&tent,cure,cure,90,&patient);
        patient.Init(eCreaturePikeman,3,&lead,COMBAT_ATTACKER,1,90,1);
        patient.numTroops = 2;
        patient.residualDamage = 4;
        Era::battleAction(battle,Era::SelectedStack,&patient);
        Era::BattleMemory next(who,left,right);
        check(!next.recall(source,target) && patient.residualDamage==4 && patient.numTroops==2,
              "Replacing the patient cancels the follow-up without touching the new stack");
    }
    Era::setCareerValue(lead.id,Era::MachineUpgrades+18,0);
}

static void checkTrap()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    hero lead;
    lead.initialize(eHeroGier);
    lead.playerOwner = 0;
    Era::setCareerValue(lead.id,Era::MachineUpgrades+15,1);
    battle.Heroes[1] = &lead;
    battle.IsHuman[1] = true;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    army& troops = battle.Armies[0][0];
    army& cart = battle.Armies[1][0];
    troops.Init(eCreaturePikeman,1000,NULL,COMBAT_ATTACKER,0,87,0);
    troops.origHitPoints = troops.sMonInfo.hitPoints = 10;
    cart.Init(eCreatureAmmoCart,1,&lead,COMBAT_DEFENDER,0,88,-1);
    cart.origHitPoints = cart.sMonInfo.hitPoints = 100;
    cart.residualDamage = 60;
    bool blocked = false;
    check(Era::physicalImpact(Era::PhysicalSecondary,troops,cart,39,false,false,blocked)==39 && troops.numTroops==1000,
          "The Cart trap waits until the lethal hit");
    check(Era::physicalImpact(Era::PhysicalSecondary,troops,cart,40,false,false,blocked)==40 && troops.numTroops==550,
          "A wounded Cart with Booby Trap I returns 4500 damage on destruction");
    Era::setCareerValue(lead.id,Era::MachineUpgrades+15,0);
}

static void checkRecovery()
{
    hero who;
    who.initialize(eHeroGier);
    who.playerOwner = 0;
    who.SetPrimarySkill(ePriSkillKnowledge,10);
    for (int i=0; i<kNumSecSkills; ++i)
        who.SSLevel[i] = eMasteryNone;
    Era::setCareerValue(who.id,Era::ServiceBonus,5);
    const int limit = Era::spellLimit(&who);
    check(limit>=3 && who.equip_artifact(eArtifactAmmoCart,eArtifactSlotWarMachine2),
          "An Ammo Cart at one hundred percent efficiency");
    who.mana = short(limit-3);
    rewardHero(who, Era::FieldTrophies);
    check(who.mana==limit-1, "The Cart gives the two spell points it shows");
    who.mana = short(limit-2);
    rewardHero(who, Era::FieldTrophies);
    check(who.mana==limit, "The Cart completes an exact refill");
    Era::setCareerValue(who.id,Era::ServiceBonus,0);
}

static void checkLesson()
{
    hero& who=*gpGame->GetHero(eHeroGier);
    hero original=who;
    who.initialize(eHeroGier);
    who.Level = 6;
    who.playerOwner = 0;
    const bool human = gpGame->player[0].isHuman;
    gpGame->player[0].isHuman = false;
    int seed;
    for (seed=0; seed<1000; ++seed) {
        SRand(seed);
        if (SRandom(0,23)==12)
            break;
    }
    const int key = Era::MachineUpgrades;
    who.SSLevel[eSecSkillLeadership] = eMasteryNone;
    who.SSLevel[eSecSkillPathfinding] = eMasteryExpert;
    Era::LevelPlan plan(&who,0,who.Level);
    SRand(seed);
    Era::runLevel(&who,plan,Era::HeroLevelPhaseLessons);
    check(!Era::careerValue(who.id,key), "Pathfinding cannot teach the AI Artificial Glory");
    who.SSLevel[eSecSkillPathfinding] = eMasteryNone;
    who.SSLevel[eSecSkillLeadership] = eMasteryBasic;
    Era::LevelPlan trained(&who,0,who.Level);
    SRand(seed);
    Era::runLevel(&who,trained,Era::HeroLevelPhaseLessons);
    check(Era::careerValue(who.id,key)==1, "The AI learns Artificial Glory with Basic Leadership");
    who=original;
    gpGame->player[0].isHuman = human;
    for (int i=0; i<24; ++i)
        Era::setCareerValue(who.id,key+i,0);
}

static void checkLuck()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    hero lead;
    lead.initialize(eHeroGier);
    lead.playerOwner = 0;
    Era::setRank(&lead, eSecSkillLuck, 3);
    battle.Heroes[0] = &lead;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    army& a = battle.Armies[0][0];
    army& d = battle.Armies[1][0];
    a.Init(eCreaturePikeman, 200, &lead, COMBAT_ATTACKER, 0, 87, 0);
    d.Init(eCreaturePikeman, 300, NULL, COMBAT_DEFENDER, 0, 88, 0);
    Era::clearTraining();
    Era::beginHits();
    bool show=false, good=false, blocked=false;
    for (int reply=0; reply<2; ++reply) {
        int seed;
        for (seed=0; seed<1000; ++seed) {
            SRand(seed);
            const int first=SRandom(0,99), second=SRandom(0,99);
            if ((first<4)==!reply && (second<4)==bool(reply))
                break;
        }
        check(seed<1000,"Force each stack's luck independently");
        setLuck(a,-1);
        setLuck(d,-1);
        SRand(seed);
        Era::castLots(battle,&a,d.gridIndex,false);
        check(Era::luckOf(&a,&d,show,good)==(reply ? 0 : -1) && show==!reply && !good,
              "The acting stack uses only its own bad luck");
        battle.currArmyGroup = battle.currControl = COMBAT_DEFENDER;
        check(Era::strikeHit(&d,&a,492,false,false,false,blocked)==(reply ? 246 : 492),
              "A bad attack leaves retaliation intact and a bad reply halves it");
        battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
        setLuck(a,1);
        setLuck(d,1);
        SRand(seed);
        Era::castLots(battle,&a,d.gridIndex,false);
        check(Era::luckOf(&a,&d,show,good)==(reply ? 0 : 170) &&
              Era::luckOf(&a,&d,show,good)==(reply ? 0 : 170),
              "Expert Luck applies to each of the hero's hits");
        check(Era::luckOf(&d,&a,show,good)==(reply ? 150 : 0) && show==bool(reply) && good==bool(reply),
              "A neutral retaliation keeps its own luck without the opposing hero's multiplier");
        check(!Era::luckOf(&d,&d,show,good) && !show, "Self damage never rolls a lucky retaliation");
        if (reply) {
            setLuck(d,6);
            SRand(seed);
            Era::castLots(battle,&a,d.gridIndex,false);
            check(Era::luckOf(&d,&a,show,good)==160 && show && good, "Neutral Luck above five increases damage");
            d.Init(eCreaturePikeman, 300, NULL, COMBAT_DEFENDER, 0, 88, 0);
            check(!Era::luckOf(&d,&a,show,good), "A new stack cannot inherit its predecessor's lucky answer");
        }
    }
    Era::clearTraining();
}
}

// Shared stack identity for opening casualties and later combat actions.
static void checkFixWorkshop()
{
    FixWorkshop::checkPurchase();
    FixWorkshop::checkLesson();
    FixWorkshop::checkRecovery();
    FixWorkshop::checkCrippling();
    FixWorkshop::checkMachineOrders();
    FixWorkshop::checkTrap();
    FixWorkshop::checkLuck();
    TestBattle match;
    army& stack = match.battle->Armies[0][0];
    stack.Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    const int first = Era::stackGeneration(stack);
    army preview;
    preview.group = stack.group;
    preview.index = stack.index;
    preview.armyType = stack.armyType;
    Era::startStack(preview);
    check(first > 0 && !Era::stackGeneration(preview) && Era::stackGeneration(stack) == first,
          "An estimate cannot replace the registered battle stack");
    stack.numTroops = 0;
    check(Era::stackGeneration(stack) == first, "A fallen stack keeps its identity");
    stack.Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    check(Era::stackGeneration(stack) > first, "A second Pikeman stack in the same slot has a new identity");
    Era::endScenario();
    check(!Era::stackGeneration(stack), "Stack identity is inactive with ERA disabled");
}
