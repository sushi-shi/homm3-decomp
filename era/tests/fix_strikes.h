// Use actual deployed commanders and the engine's retaliation scope.
namespace FixStrikes {

static void officer(combatManager& b, hero& leader, int side, int path, int kills, int faction)
{
    leader.playerOwner=side;
    b.Heroes[side]=&leader;
    Era::resetCareer(leader.id);
    Era::setCareerValue(leader.id,Era::CommanderPath,path);
    Era::setCareerValue(leader.id,Era::CommanderKills,kills);
    Era::Commander npc={0};
    npc.status=1;
    npc.faction=faction;
    npc.level=7;
    npc.abilities=16;
    // officerCast refreshes its profile from the hero's actual commander.
    Era::saveCommander(leader.id,npc);
    Era::CommanderStatsResult stats={0};
    Era::Officer profile={0};
    check(Era::commanderNumbers(&leader,npc,false,stats,Era::commanderBattle,&profile),
          "Prepare the Commander for its first strike");
    army& a=b.Armies[side][0];
    a.Init(TCreatureType(eCreatureCommanderAttacker+side*kNumTownTypes+faction),
           1,&leader,ECombatSide(side),0,side ? 97 : 87,-1);
    Era::joinOfficer(&a,&leader,profile,stats);
}

static void construction()
{
    // ACM 37702-37770 passes the chosen field machine to BU:S. The
    // narrower ordinary-creature predicate excludes all three machines.
    for (int side=0; side<2; ++side)
        for (int unit=eCreatureBallista; unit<=eCreatureAmmoCart; ++unit) {
            TestBattle match;
            combatManager& b=*match.battle;
            b.currArmyGroup=b.currControl=ECombatSide(side);
            b.currArmyIndex=0;
            const int start=side ? 90 : 87;
            const int next=side ? 89 : 88;
            b.gAdjacentIndex[start][side ? COMBAT_DIRECTION_WEST : COMBAT_DIRECTION_EAST]=next;
            army& caller=b.Armies[side][0];
            caller.Init(eCreaturePikeman,3,NULL,ECombatSide(side),0,start,0);
            Era::BattleArrival r={0};
            r.count=1;
            r.hex=next;
            const int invalid[]={eCreatureCatapult,eCreatureArrowTower,eCreatureCommanderAttacker};
            for (int i=0; i<3; ++i) {
                r.unit=invalid[i];
                check(!Era::callReinforcement(caller,r) && !b.cell[next].HasArmy(),
                      "A field deployment cannot create a siege fixture or a second commander");
            }
            r.unit=unit;
            r.health=r.attack=r.defense=1500;
            b.cell[next].attributes|=hexcell::IS_BLOCKED;
            check(!Era::callReinforcement(caller,r),"The Constructor cannot summon on an obstacle");
            b.cell[next].attributes=0;
            army* placed=Era::callReinforcement(caller,r);
            check(placed && placed->armyType==unit && placed->group==side && placed->numTroops==1 &&
                  b.cell[next].get_army()==placed && !placed->Is(creatureSummoned) &&
                  placed->sMonInfo.hitPoints==akCreatureTypeTraits[unit].hitPoints*3/2 &&
                  placed->origHitPoints==placed->sMonInfo.hitPoints,
                  "A Constructor places one field machine with the requested strength on its own side");
            check(!Era::callReinforcement(caller,r) && b.numArmies[side]==2,
                  "An occupied deployment hex cannot overwrite its machine");
        }
}

static void responses()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero left, right;
    left.initialize(eHeroGier);
    right.initialize(eHeroSolmyr);
    Era::clearRounds();
    Era::beginCommanders();
    officer(b,left,0,13,35,0);
    officer(b,right,1,12,25,0);
    army& counter=b.Armies[0][0];
    army& sniper=b.Armies[1][0];
    b.currArmyGroup=b.currControl=COMBAT_DEFENDER;
    b.currArmyIndex=0;
    counter.sMonInfo.numShots=5;
    sniper.sMonInfo.numShots=0;
    Era::regroup(b);
    check(counter.sMonInfo.numShots==5 && sniper.sMonInfo.numShots==1,
          "The defending Sniper reloads without changing the other commander");
    bool blocked=false;
    Era::aimAt(&counter);
    Era::strikeHit(&sniper,&counter,100,true,false,true,blocked);
    check(!sniper.sMonInfo.numShots,"The Sniper spends its shot even when ammunition was supplied");
    Era::regroup(b);
    sniper.sMonInfo.numShots=0;
    Era::strikeHit(&sniper,&counter,100,true,false,true,blocked);
    check(!sniper.sMonInfo.numShots,"A shot already spent by the engine cannot leave negative ammunition");
    Era::aimAt(&sniper);
    check(Era::strikeHit(&counter,&sniper,100,false,false,true,blocked)==100,
          "A first strike against the acting stack is not a Retaliator response");
    {
        Era::Answer answer(counter);
        check(Era::strikeHit(&counter,&sniper,100,false,false,true,blocked)==140,
              "A Retaliator receives its bonus during the actual response");
    }
    check(Era::strikeHit(&counter,&sniper,100,false,false,true,blocked)==100,
          "A finished response cannot increase the following strike");
    Era::beginCommanders();
    Era::clearRounds();
}

static void responders()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero right;
    right.initialize(eHeroSolmyr);
    Era::clearRounds();
    Era::beginCommanders();
    officer(b,right,1,0,0,4);
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    army& victim=b.Armies[0][0];
    victim.Init(eCreaturePikeman,20,NULL,COMBAT_ATTACKER,0,87,0);
    army& eater=b.Armies[1][0];
    army& temporary=b.Armies[1][1];
    army& bones=b.Armies[1][2];
    temporary.Init(eCreatureSkeletonWarrior,5,&right,COMBAT_DEFENDER,1,80,-1);
    bones.Init(eCreatureSkeleton,8,&right,COMBAT_DEFENDER,2,81,1);
    b.numArmies[1]=3;
    Era::beginAction(b,&victim,COMBAT_ACTION_ARMY_MELEE_ATTACK,eater.gridIndex);
    {
        Era::Answer response(eater);
        Era::aimAt(&victim);
        Era::weighHit(&eater,&victim,200,200,false,false);
        victim.numTroops=0;
    }
    Era::endAction(b,&victim);
    check(bones.numTroops==12 && bones.origNumTroops==12 && temporary.numTroops==5,
          "The answering Soul Eater raises its own permanent stack before the winning blow is settled");
    Era::closeAction(b);
    check(bones.numTroops==12,"The following turn does not pay a Soul Eater twice");
    Era::beginCommanders();
    Era::clearRounds();
}

static void defendingSet()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero leader;
    leader.initialize(THeroID(1));
    leader.playerOwner=1;
    b.Heroes[1]=&leader;
    Era::clearRounds();
    Era::resetCareer(leader.id);
    const int basilisk[]={10,15,19,27};
    for (int i=0; i<4; ++i)
        check(leader.equip_artifact(TArtifact(basilisk[i]),eArtifactSlotAny),"Equip the defender's Basilisk set");
    b.IsHuman[0]=true;
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    b.turn_number=1;
    b.numArmies[0]=2;
    army& enemy=b.Armies[0][0];
    army& engine=b.Armies[0][1];
    army& ally=b.Armies[1][0];
    enemy.Init(eCreaturePikeman,5,NULL,COMBAT_ATTACKER,0,87,0);
    engine.Init(eCreatureCatapult,1,NULL,COMBAT_ATTACKER,1,52,-1);
    ally.Init(eCreaturePikeman,5,&leader,COMBAT_DEFENDER,0,97,0);
    Era::fieldTraining(b);
    trainFirst(b);
    check(enemy.get_spell_time(eSpellPoison)==2 && !engine.get_spell_time(eSpellPoison) &&
          !ally.get_spell_time(eSpellPoison) && !ally.get_spell_time(eSpellCurse),
          "A defending Basilisk set poisons only opposing troops and spares the Catapult");
    Era::clearRounds();
}

static void lateMachines(int rank)
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero leader;
    leader.initialize(THeroID(1));
    leader.playerOwner=1;
    b.Heroes[1]=&leader;
    Era::clearRounds();
    Era::resetCareer(leader.id);
    Era::setCareerValue(leader.id,Era::MachineUpgrades+9,1);
    Era::setCareerValue(leader.id,Era::MachineUpgrades+21,rank);
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    b.turn_number=1;
    b.Armies[0][0].Init(eCreaturePikeman,5,NULL,COMBAT_ATTACKER,0,87,0);
    b.numArmies[1]=13;
    for (int i=0; i<13; ++i)
        b.Armies[1][i].Init(i==11 ? eCreatureAmmoCart : eCreaturePikeman,1,&leader,COMBAT_DEFENDER,
                            i,28+17*(i/3)+i%3,-1);
    army& cart=b.Armies[1][11];
    army& troop=b.Armies[1][12];
    Era::fieldTraining(b);
    const int attack=cart.sMonInfo.attackSkill,defense=cart.sMonInfo.defenseSkill;
    const int hp=cart.sMonInfo.hitPoints;
    const Era::BattleTrainingResult* plan=Era::fieldBonuses(&leader);
    trainFirst(b);
    check(plan && cart.sMonInfo.attackSkill==attack && cart.sMonInfo.defenseSkill==defense+5 &&
          cart.sMonInfo.hitPoints==hp*plan->efficiency/100+250,
          "Fortification applies after efficiency to an extra defending cart in slot eleven");
    int count=0;
    for (int spell=eSpellShield; spell<=eSpellFireShield; ++spell) {
        const int turns=cart.get_spell_time(SpellID(spell));
        if (turns) {
            ++count;
            const float strength=spell==eSpellShield ? cart.shieldDamageFactor :
                                 spell==eSpellAirShield ? cart.airShieldDamageFactor : cart.fire_shield_strength;
            const float expected=spell==eSpellFireShield ? 0.33f : 0.66f;
            check(turns==99 && strength==expected,"Each enchanted machine shield keeps its own duration and strength");
        }
        check(troop.get_spell_time(SpellID(spell))==(rank==3 ? 1 : 0),
              "A defending troop in slot twelve gains all three shields only at level three");
    }
    check(count==rank,"Each Shield Enchantment level grants that many different spells to a late machine");
    Era::clearRounds();
}

static void oldScouts()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero leader;
    leader.initialize(THeroID(1));
    leader.playerOwner=0;
    b.Heroes[0]=&leader;
    Era::clearRounds();
    Era::resetCareer(leader.id);
    // A reference save can contain a preparation for the previous attacker.
    Era::store(Era::Preparation,0,1);
    Era::store(Era::Preparation,2,37);
    army& pike=b.Armies[0][0];
    pike.Init(eCreaturePikeman,5,&leader,COMBAT_ATTACKER,0,87,0);
    b.Armies[1][0].Init(eCreaturePikeman,5,NULL,COMBAT_DEFENDER,0,97,0);
    const int attack=pike.sMonInfo.attackSkill;
    Era::fieldTraining(b);
    check(pike.sMonInfo.attackSkill==attack && Era::read(Era::Preparation,2)==37,
          "Opening an old save ignores the scout report from its previous battle");
    Era::store(Era::Preparation,0,0);
    Era::store(Era::Preparation,2,0);
    Era::clearRounds();
}

static void artillery()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero leader;
    b.Heroes[0]=&leader;
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    b.turn_number=1;
    b.giNextAction=COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    army& gun=b.Armies[0][0];
    army& target=b.Armies[1][0];
    Era::clearRounds();
    leader.initialize(THeroID(1));
    leader.playerOwner=0;
    Era::resetCareer(leader.id);
    for (int level=1; level<=2; ++level) {
        Era::setRank(&leader,eSecSkillBattlefieldBallistics,level);
        gun.Init(eCreatureBallista,1,&leader,COMBAT_ATTACKER,0,52,1);
        target.Init(eCreaturePikeman,5000,NULL,COMBAT_DEFENDER,0,97,0);
        Era::fieldTraining(b);
        gun.groupToAttack=target.group;
        gun.indexToAttack=target.index;
        gun.targetCellIndex=target.gridIndex;
        gun.sMonInfo.numShots=10;
        Era::beginAction(b,&gun,COMBAT_ACTION_ARMY_SHOOT_ATTACK,target.gridIndex);
        gun.range_attack();
        Era::endAction(b,&gun);
        const Era::BattleTrainingResult* plan=Era::fieldBonuses(&leader);
        check(plan && plan->shots==level && !Era::extraBallistaShots(&leader) &&
              gun.sMonInfo.numShots==10-level && target.numTroops>0,
              "Basic and Advanced Artillery match the shots spent in an actual volley");
    }
    b.numArmies[0]=2;
    army& pike=b.Armies[0][1];
    const int specialists[]={6,54,81,97};
    for (int i=0; i<4; ++i) {
        leader.initialize(THeroID(specialists[i]));
        leader.playerOwner=0;
        leader.Level=16;
        Era::resetCareer(leader.id);
        gun.Init(eCreatureBallista,1,&leader,COMBAT_ATTACKER,0,52,1);
        pike.Init(eCreaturePikeman,5,&leader,COMBAT_ATTACKER,1,87,0);
        const int low=gun.sMonInfo.damageLowBound,high=gun.sMonInfo.damageHighBound;
        const int minimum=pike.sMonInfo.damageLowBound,maximum=pike.sMonInfo.damageHighBound;
        Era::fieldTraining(b);
        check(gun.sMonInfo.damageLowBound==low+2 && gun.sMonInfo.damageHighBound==high+2 &&
              pike.sMonInfo.damageLowBound==minimum && pike.sMonInfo.damageHighBound==maximum,
              "Each level 16 Ballista specialist gives only the Ballista two damage");
    }
    Era::clearRounds();
}

static void influence()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero left, right;
    left.initialize(eHeroGier);
    right.initialize(eHeroSolmyr);
    Era::clearRounds();
    Era::beginCommanders();
    officer(b,left,0,0,0,1);
    officer(b,right,1,0,0,6);
    army& guard=b.Armies[0][1];
    army& foe=b.Armies[1][1];
    guard.Init(eCreaturePikeman,20,&left,COMBAT_ATTACKER,1,88,0);
    foe.Init(eCreaturePikeman,20,&right,COMBAT_DEFENDER,1,96,0);
    b.numArmies[0]=b.numArmies[1]=2;
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    army& priest=b.Armies[0][0];
    Era::aimAt(&guard);
    bool blocked=false;
    check(Era::officerCast(priest,guard.gridIndex,eSpellTailWind,3),"The Hierophant can cast another spell");
    guard.SetSpellInfluence(eSpellShield,5,eMasteryAdvanced,&left);
    check(Era::strikeHit(&foe,&guard,100,false,false,false,blocked)==100,
          "The hero's Shield cannot inherit the Hierophant's Haste");
    guard.CancelIndividualSpell(eSpellShield);
    check(Era::officerCast(priest,guard.gridIndex,eSpellShield,3) &&
          Era::strikeHit(&foe,&guard,100,false,false,false,blocked)<100 &&
          Era::strikeHit(&foe,&guard,100,false,false,false,blocked)==100,
          "A successful Hierophant Shield absorbs only the first hit");
    {
        Era::OfficerInfluence cast(&guard,eSpellShield);
        guard.SetSpellInfluence(eSpellShield,5,eMasteryAdvanced,NULL);
    }
    guard.SetSpellInfluence(eSpellShield,6,eMasteryAdvanced,&left);
    check(Era::strikeHit(&foe,&guard,100,false,false,false,blocked)==100,
          "A recast by the hero replaces an unspent commander Shield");
    {
        Era::OfficerInfluence cast(&guard,eSpellShield);
        guard.Init(eCreaturePikeman,20,&left,COMBAT_ATTACKER,1,88,0);
        guard.SetSpellInfluence(eSpellShield,5,eMasteryAdvanced,NULL);
    }
    check(Era::strikeHit(&foe,&guard,100,false,false,false,blocked)==100,
          "Replacing a stack with another Pikeman during a cast cannot transfer the charge");
    b.currArmyGroup=b.currControl=COMBAT_DEFENDER;
    check(Era::officerCast(b.Armies[1][0],foe.gridIndex,eSpellBloodLust,3) &&
          Era::weighHit(&foe,&guard,100,100,false,false)>100,
          "An Ogre Leader's own Bloodlust strengthens a hit");
    foe.CancelIndividualSpell(eSpellBloodLust);
    foe.SetSpellInfluence(eSpellBloodLust,3,eMasteryAdvanced,&right);
    check(Era::weighHit(&foe,&guard,100,100,false,false)==100,
          "Dispelling Bloodlust removes the Ogre Leader's unspent bonus");
    Era::beginCommanders();
    Era::clearRounds();
}

static void general()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero left, right;
    left.initialize(eHeroGier);
    right.initialize(eHeroSolmyr);
    Era::clearRounds();
    Era::beginCommanders();
    officer(b,left,0,0,0,0);
    officer(b,right,1,26,35,0);
    b.currArmyGroup=b.currControl=COMBAT_DEFENDER;
    b.currArmyIndex=0;
    army& enemy=b.Armies[0][0];
    army& foe=b.Armies[0][1];
    army& leader=b.Armies[1][0];
    army& mate=b.Armies[1][1];
    foe.Init(eCreatureNosferatu,2,&left,COMBAT_ATTACKER,1,96,0);
    mate.Init(eCreaturePikeman,10,&right,COMBAT_DEFENDER,1,98,1);
    b.numArmies[0]=b.numArmies[1]=2;
    const unsigned flags=foe.sMonInfo.attributes;
    const int attack=foe.sMonInfo.attackSkill;
    const int speed=mate.sMonInfo.speed;
    const int defense=mate.sMonInfo.defenseSkill;
    Era::beginAction(b,&leader,COMBAT_ACTION_ARMY_MELEE_ATTACK,enemy.gridIndex);
    enemy.numTroops=0;
    unsigned seed=1;
    for (; seed<1000; ++seed) {
        SRand(seed);
        if (SRandom(0,99)<20)
            break;
    }
    SRand(seed);
    Era::endAction(b,&leader);
    check(foe.sMonInfo.attributes==(flags|creatureDone|creatureDefending) && !foe.retaliationCount,
          "Fear leaves Vampire Lord traits intact while ending its turn and retaliation");
    check(mate.sMonInfo.speed==speed,"A General waits for the next turn to rally allies");
    Era::closeAction(b);
    check(foe.sMonInfo.attackSkill==attack && mate.sMonInfo.speed==speed+1 &&
          mate.sMonInfo.defenseSkill==defense+4,"A defending General rallies only its own side");
    Era::closeAction(b);
    check(mate.sMonInfo.speed==speed+1,"The General grants the rally only once");
    Era::beginCommanders();
    Era::clearRounds();
}

}

static void checkFixStrikes()
{
    FixStrikes::defendingSet();
    FixStrikes::lateMachines(2);
    FixStrikes::lateMachines(3);
    FixStrikes::oldScouts();
    FixStrikes::artillery();
    FixStrikes::construction();
    if (Era::unitAvailable(eCreatureCommanderAttacker)) {
        FixStrikes::responses();
        FixStrikes::responders();
        FixStrikes::general();
        FixStrikes::influence();
    }
}
