namespace RankChecks {

// 38150. The front and rear of a Cavalier have different neighbors.
// The wide neighbor above it occupies two hexes around its front.
//        [ 78 79 ]
//    95  [ 96 97 ]  98
static void lichSplash()
{
    hero* who = gpGame->GetHero(eHeroGier);
    who->playerOwner = 5;
    who->Level = 20;
    Era::careerRates();
    Era::clearRounds();
    TestBattle match;
    combatManager& b = *match.battle;
    b.mainWindow = NULL;
    b.EventCell = NULL;
    b.OnAntiMagicGarrison = false;
    b.autoCombatOn = 0;
    b.gbThisNetHasControl = 1;
    b.Heroes[0] = who;
    b.iPlayer[0] = 5;
    b.IsHuman[0] = b.IsHuman[1] = false;
    b.IsLocalHuman[0] = b.IsLocalHuman[1] = false;
    b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
    b.currArmyIndex = 1;
    b.turn_number = 1;
    b.Armies[0][0].Init(eCreaturePikeman,5,who,COMBAT_ATTACKER,0,87,0);
    army& target = b.Armies[1][0];
    army& front = b.Armies[1][1];
    army& rear = b.Armies[1][2];
    army& wide = b.Armies[1][3];
    target.Init(eCreatureCavalier,2,NULL,COMBAT_DEFENDER,0,97,0);
    front.Init(eCreatureCrusader,2,NULL,COMBAT_DEFENDER,1,95,1);
    rear.Init(eCreatureCrusader,2,NULL,COMBAT_DEFENDER,2,98,2);
    wide.Init(eCreatureCavalier,2,NULL,COMBAT_DEFENDER,3,79,3);
    b.numArmies[1] = 4;
    b.gAdjacentIndex[96][COMBAT_DIRECTION_WEST] = 95;
    b.gAdjacentIndex[96][COMBAT_DIRECTION_EAST] = 97;
    b.gAdjacentIndex[96][COMBAT_DIRECTION_NORTHWEST] = 78;
    b.gAdjacentIndex[96][COMBAT_DIRECTION_NORTHEAST] = 79;
    b.gAdjacentIndex[97][COMBAT_DIRECTION_WEST] = 96;
    b.gAdjacentIndex[97][COMBAT_DIRECTION_EAST] = 98;
    b.gAdjacentIndex[97][COMBAT_DIRECTION_NORTHWEST] = 79;

    Era::Commander npc = {0};
    if (!Era::commanderState(who,npc)) {
        check(false, "The AI has a Commander");
        return;
    }
    npc.status = 1;
    npc.faction = eTownCastle;
    npc.abilities |= 16; // Shooting
    Era::saveCommander(who->id,npc);
    Era::setCareerValue(who->id,Era::CommanderPath,18);
    Era::setCareerValue(who->id,Era::CommanderKills,0);
    Era::beginCommanders();
    b.numArmies[0] += Era::putCommander(b,0,1,false);
    if (b.numArmies[0] != 2) {
        check(false, "The Lich enters battle");
        return;
    }
    army& lich = b.Armies[0][1];
    bool blocked = false;
    Era::beginAction(b,&lich,COMBAT_ACTION_ARMY_SHOOT_ATTACK,96);
    Era::aimAt(&target);
    int hit = Era::strikeHit(&lich,&target,20,true,false,true,blocked);
    check(hit == 20 && Era::impactHex(&target) == 96 && target.get_second_grid_index() == 96 &&
          front.residualDamage == 11 && !rear.residualDamage && wide.residualDamage == 11 && !target.residualDamage,
          "The computer Lich hits a wide neighbor of the front hex only once");

    b.iPlayer[1] = 0;
    b.IsLocalHuman[1] = b.IsHuman[1] = true;
    Era::beginAction(b,&lich,COMBAT_ACTION_ARMY_SHOOT_ATTACK,97);
    Era::aimAt(&target);
    Era::strikeHit(&lich,&target,20,true,false,true,blocked);
    check(front.residualDamage == 11 && rear.residualDamage == 11 && wide.residualDamage == 22,
          "The computer can target the rear even when no human has clicked");

    who->playerOwner = 0;
    b.iPlayer[0] = 0;
    b.iPlayer[1] = -1;
    b.IsLocalHuman[0] = b.IsHuman[0] = true;
    b.IsLocalHuman[1] = b.IsHuman[1] = false;
    gConfig.QuickCombat = 0;
    Era::beginAction(b,&lich,COMBAT_ACTION_ARMY_SHOOT_ATTACK,97);
    gConfig.QuickCombat = 1;
    Era::aimAt(&target);
    Era::strikeHit(&lich,&target,20,true,false,true,blocked);
    check(Era::impactHex(&target) == 97 && front.residualDamage == 11 && rear.residualDamage == 22 &&
          wide.residualDamage == 33, "The human's click on the rear centers the cloud there");
    Era::beginAction(b,&lich,COMBAT_ACTION_ARMY_SHOOT_ATTACK,95);
    Era::aimAt(&target);
    check(Era::impactHex(&target) == 96,
          "A follow-up against another victim cannot inherit an unrelated impact hex");
    recordCommanders(b).settleCommanders();
}

}
