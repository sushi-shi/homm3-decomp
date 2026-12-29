#include "era_trainer_window.h"

// The second war machine option changes the Commander panel and the reinforcements together.
// The other two track levels and quantities independently for each hero.
namespace MachineChecks {

static void officer(hero* who, const char* text)
{
    Era::Commander npc = {0};
    Era::resetCommander(who->id);
    if (!Era::commanderState(who,npc)) {
        check(false,"create the Commander before combat");
        return;
    }
    npc.level = 4;
    Era::saveCommander(who->id,npc);
    Era::CommanderStatsResult stats;
    check(Era::commanderStats(who,stats) && !strcmp(stats.classText,text),text);
}

// A level ten hero with three field catapults kills one extra creature up to and including 15.
static void shot(const army& guns, army& prey, int roll, bool simulated, int survivors)
{
    for (int seed = 0; seed < 10000; ++seed) {
        SRand(seed);
        if (Random(0,99) != roll)
            continue;
        SRand(seed);
        const int damage = Era::stackDamage(&guns,&prey,20,true,simulated);
        check(damage == 20 && prey.numTroops == survivors,
              simulated ? "estimating a catapult shot kills nobody" :
              roll == 16 ? "a roll of 16 misses the extra kill" :
              "a roll of 15 crushes one enemy but spares the last creature");
        return;
    }
    check(false,"find the catapult roll");
}

static void catapultControls(hero* who)
{
    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = who;
    b.EventCell = NULL;
    b.numArmies[1] = 0;
    b.turn_number = 0;
    b.currArmyIndex = NO_COMBAT_STACK;
    b.autoCombatOn = 1;
    b.m_turnSinceLastEnchanter[0] = b.m_turnSinceLastEnchanter[1] = 0;
    b.m_artifactCastPending[0] = b.m_artifactCastPending[1] = 0;
    b.ResetRound();
    who->SSLevel[eSecSkillSiegeBallistics] = eMasteryBasic;
    Era::machineStart(b);
    army& engine = b.Armies[0][0];
    if (!Era::deployMachine(engine,who,eCreatureCatapult,0,0,0,119)) {
        check(false,"deploy a Basic Ballistics Catapult in the field");
        Era::collectMachines(b,0);
        b.Heroes[0] = NULL;
        return;
    }

    const int creatures = gConfig.AutoCreatures;
    const int catapult = gConfig.AutoCatapult;
    gConfig.QuickCombat = 0;
    gConfig.AutoCreatures = 0;
    gConfig.AutoCatapult = 1;
    check(!b.is_computer_action(&engine),"Auto Catapult leaves the field machine to its hero");
    gConfig.AutoCreatures = 1;
    gConfig.AutoCatapult = 0;
    check(b.is_computer_action(&engine),"Auto Creatures controls a field Catapult");
    gConfig.QuickCombat = 1;
    engine.sMonInfo.numShots = 1;
    check(engine.can_shoot(NULL), "a field Catapult can use its final shot");
    engine.sMonInfo.numShots = 0;
    check(!engine.can_shoot(NULL) && !b.NextArmy(false),
          "an empty field Catapult cannot shoot or claim another turn");
    Era::collectMachines(b,0);

    b.fortificationLevel = eFortificationFort;
    b.currArmyIndex = NO_COMBAT_STACK;
    engine.Init(eCreatureCatapult,1,who,COMBAT_ATTACKER,0,119,-1);
    gConfig.QuickCombat = 0;
    check(!b.is_computer_action(&engine),"Auto Creatures leaves the siege machine to its hero");
    gConfig.AutoCreatures = 0;
    gConfig.AutoCatapult = 1;
    check(b.is_computer_action(&engine),"Auto Catapult controls a real siege Catapult");
    gConfig.QuickCombat = 1;
    gConfig.AutoCreatures = creatures;
    gConfig.AutoCatapult = catapult;
    engine.sMonInfo.numShots = 0;
    check(!b.NextArmy(false),"an empty siege Catapult loses the turn");
    b.Heroes[0] = NULL;
}

static void catapultTable(int health,int shots)
{
    const TCreatureTypeTraits& field = akCreatureTypeTraits[124];
    const TCreatureTypeTraits& siege = akCreatureTypeTraits[eCreatureCatapult];
    check(field.m_name && field.m_plural_name && siege.m_name && siege.m_plural_name && !strcmp(field.m_name,siege.m_name) &&
          !strcmp(field.m_plural_name,siege.m_plural_name) && field.attributes==132197 &&
          field.hitPoints==health && field.numShots==shots && field.baseFightValue==650 &&
          field.cost[GOLD]==1000 && field.attackSkill==10 && field.defenseSkill==10,
          "the alternate Catapult shares both names and flags but has its own health and shots");
}

static void field()
{
    catapultTable(250,24);
    hero* lead = gpGame->GetHero(eHeroThorgrim);
    hero* foe = gpGame->GetHero(eHeroCragHack);
    lead->playerOwner = 0;
    foe->playerOwner = 5;
    catapultControls(lead);
    lead->Level = 10;
    lead->SetPrimarySkill(ePriSkillDefense,5);
    lead->SSLevel[eSecSkillSiegeBallistics] = eMasteryExpert;
    lead->SSLevel[eSecSkillFirstAid] = eMasteryAdvanced;
    officer(lead,"Provides an additional First Aid Tent");
    officer(foe,"Provides an additional Ballista");

    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = lead;
    b.Heroes[1] = foe;
    b.iPlayer[1] = 5;
    army& patient = b.Armies[0][0];
    army& prey = b.Armies[1][0];
    patient.Init(eCreaturePikeman,20,lead,COMBAT_ATTACKER,0,87,0);
    prey.Init(eCreaturePikeman,2,foe,COMBAT_DEFENDER,0,97,0);
    Era::machineStart(b);
    Era::beginCommanders();
    army& guns = b.Armies[0][1];
    b.numArmies[0] += Era::deployMachine(guns,lead,eCreatureCatapult,0,0,1,119);
    b.numArmies[0] += Era::putCommander(b,0,b.numArmies[0],false);
    b.numArmies[1] += Era::putCommander(b,1,b.numArmies[1],false);
    army& tent = b.Armies[0][3];
    army& gun = b.Armies[1][2];
    check(b.numArmies[1] == 3 && gun.armyType == eCreatureBallista && gun.numTroops == 1,
          "an Ogre Leader above level four brings a single Ballista");
    check(b.numArmies[0] == 4 && tent.armyType == eCreatureFirstAidTent && tent.numTroops == 1,
          "a Hierophant above level four brings a single First Aid Tent");
    if (b.numArmies[0] == 4) {
        b.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
        shot(guns,prey,15,true,2);
        shot(guns,prey,16,false,2);
        shot(guns,prey,15,false,1);
        shot(guns,prey,15,false,1);

        patient.numTroops = 2;
        const int hp = patient.sMonInfo.hitPoints;
        SRand(55);
        const int power = 3*Random(1,25)+5;
        SRand(55);
        Era::battleAction(b, Era::TurnBegins, &tent);
        check(Era::tentTarget(b,0) == 0 && Era::tentHeals(&patient) == power &&
              patient.numTroops*hp-patient.residualDamage == 2*hp+power,
              "the Hierophant's tent adds Defense once after tripling the First Aid roll");
        for (int defense=99; defense<=100; ++defense) {
            lead->SetPrimarySkill(ePriSkillDefense,defense);
            patient.numTroops = 1;
            patient.residualDamage = 0;
            SRand(55);
            Era::battleAction(b, Era::TurnBegins, &tent);
            check(Era::tentHeals(&patient)==power-5+99,
                  "Defense 100 grants the same healing as the visible cap of 99");
        }
    }
    recordCommanders(b);
    Era::collectMachines(b,0);
    b.Heroes[0] = b.Heroes[1] = NULL;
}

static void orders()
{
    // One Castle smithy and one factory. Only the smithy carries stock into next week.
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.townType = eTownCastle;
    city.playerOwner = 0;
    city.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[BLACKSMITH_ID]);
    NewmapCell* gate = gpGame->worldMap.cell(4,4,0);
    gate->type = WAR_MACHINE_FACTORY;
    gate->is_trigger = true;
    Era::mondayMachines();
    check(Era::read(Era::MachineStock,0) == 2,"the first Monday stocks two Ballistas");
    gpGame->day = 2;
    Era::mondayMachines();
    check(Era::read(Era::MachineStock,0) == 2,"Tuesday leaves the workshop alone");
    gpGame->week = 2;
    gpGame->day = 1;
    Era::mondayMachines();
    check(Era::read(Era::MachineStock,0) == 4,"the smithy saves both unsold Ballistas");

    hero* who = gpGame->GetHero(eHeroThorgrim);
    who->playerOwner = 0;
    check(who->equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1) &&
          Era::collectExtraMachine(who,eArtifactBallista),"pick up a second Ballista");
    Headless::silence();
    check(Era::machineSlot(who,eArtifactSlotWarMachine1,true,NULL) && Headless::said.size() == 2 &&
          Headless::said[0].find("Level {1} {Ballista}") != std::string::npos &&
          Headless::said[0].find("{250} Hit Points") != std::string::npos &&
          Headless::said[1].find(std::string(who->name)+" has {2} "+akCreatureTypeTraits[eCreatureBallista].m_plural_name)
              != std::string::npos,
          "a right click shows level one separately from the two Ballistas");
    Headless::silence();

    hero* buyer = gpGame->GetHero(eHeroHalon);
    buyer->playerOwner = 5;
    gpGame->player[5].resources[GOLD] = 3000;
    buyer->mapX = buyer->mapY = 4;
    buyer->mapZ = 0;
    check(Era::factory(buyer,type_point(4,4,0),false),"a stocked factory handles the AI order");
    check(Era::machineAmount(buyer,2) == 2 && Era::machineAmount(buyer,0) == 1 &&
          gpGame->player[5].resources[GOLD] == 0,
          "the factory resets to two tents each Monday, leaving enough gold for one Ballista");

    who->SSLevel[eSecSkillFirstAid] = 0;
    check(who->equip_artifact(eArtifactFirstAidTent,eArtifactSlotWarMachine3) &&
          Era::collectExtraMachine(who,eArtifactFirstAidTent),"pick up a second First Aid Tent");
    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = who;
    b.EventCell = NULL;
    army& patient = b.Armies[0][0];
    patient.Init(eCreaturePikeman,20,who,COMBAT_ATTACKER,0,87,0);
    b.cell[87].armyGroup = 0;
    b.cell[87].armyIndex = 0;
    Era::machineStart(b);
    army& tents = b.Armies[0][1];
    b.numArmies[0] += Era::deployMachine(tents,who,eCreatureFirstAidTent,1,0,1,153);
    Era::settleMachines(b,false);
    patient.numTroops = 1;
    SRand(73);
    const int power = Random(2,50);
    SRand(73);
    Era::battleAction(b, Era::TurnBegins, &tents);
    char hint[256] = "Treat Pikemen";
    Era::machineHover(b,87,SELECT_FIRST_AID,hint);
    check(!strcmp(hint,"Treat Pikemen (Healing: {29-77}, resurrects: {3-8})"),
          "the two tents show the full healing and resurrection ranges for the hovered Pikemen");
    {
        Era::BattleStorage inner;
        check(Era::tentHeals(&patient) == -1, "A nested battle cannot use the outer Tent's prepared treatment");
    }
    check(Era::tentHeals(&patient) == 27+power &&
          patient.numTroops*10-patient.residualDamage == 37+power,
          "the two healing rules add their exact contributions once");
    patient.numTroops = 1;
    patient.residualDamage = 0;
    SRand(54);
    Random(2,50);
    const int second = Random(2,50);
    const int next = Random(0,32767);
    SRand(54);
    Era::battleAction(b, Era::TurnBegins, &tents);
    b.giNextActionExtra = eSpellMagicBolt;
    Era::battleAction(b, Era::ConcludingOrder, &tents, COMBAT_ACTION_CAST_SPELL, COMBAT_ACTION_CAST_SPELL);
    check(Random(0,32767) == next && Era::tentHeals(&patient) == 27+second,
          "A hero spell redraws only the two tents' random contribution");
    Era::battleAction(b, Era::TurnBegins, &tents);
    tents.Init(eCreatureFirstAidTent,2,who,COMBAT_ATTACKER,1,153,-1);
    check(Era::tentHeals(&patient) == -1, "A fresh Tent cannot use another stack's prepared treatment");
    Era::battleAction(b, Era::TurnBegins, &tents);
    check(Era::tentTarget(b, 0) == 0, "The new Tent has prepared a treatment");
    match.retry();
    check(Era::tentHeals(&patient) == -1, "Replaying clears the previous attempt's unspent treatment");
    Era::collectMachines(b,0);
    b.Heroes[0] = NULL;
}

// TrainerX 2048-2097. Typing a creature number adds troops even for a machine.
static bool trainerStack(hero* who, TCreatureType type, int slot)
{
    Era::EditDialogResult r = {0};
    r.command = Era::EditTroops;
    r.index = type;
    r.value = 1;
    return Era::trainerAction(who,NULL,NULL,r,false) && who->heroArmy.armies[slot] == type &&
        who->heroArmy.numTroops[slot] == 1;
}

static void garrisonTent(hero* lead)
{
    TestBattle match;
    combatManager& b = *match.battle;
    b.autoCombatOn = 0;
    b.numArmies[1] = 2;
    army& tent = b.Armies[1][0];
    army& patient = b.Armies[1][1];
    Era::machineStart(b);
    tent.Init(lead->heroArmy.armies[0],1,NULL,COMBAT_DEFENDER,0,97,0);
    patient.Init(eCreaturePikeman,20,NULL,COMBAT_DEFENDER,1,80,1);
    patient.numTroops = 10;
    gConfig.QuickCombat = 0;
    check(b.is_computer_action(&tent),"a garrison without a hero controls its Tent automatically");
    gConfig.QuickCombat = 1;
    Era::battleAction(b, Era::TurnBegins, &tent);
    check(Era::tentTarget(b,1) < 0 && Era::tentLoss(&patient) == 0 &&
          Era::tentHeals(&patient) == -1 && patient.numTroops == 10,
          "an unled Tent cannot resurrect the lost Pikemen under option 54");
    Era::collectMachines(b,1);

    lead->Level = 0;
    lead->SSLevel[eSecSkillFirstAid] = eMasteryNone;
    b.Heroes[1] = lead;
    b.iPlayer[1] = lead->playerOwner;
    Era::machineStart(b);
    Era::battleAction(b, Era::TurnBegins, &tent);
    check(Era::tentTarget(b,1) == 1 && Era::tentHeals(&patient) == 25 &&
          patient.numTroops*patient.sMonInfo.hitPoints-patient.residualDamage == 10*patient.sMonInfo.hitPoints+25,
          "a level-zero hero with no First Aid still gives the Tent 25 HP of healing");
    Era::collectMachines(b,1);
    b.Heroes[1] = NULL;
}

static void trainedMachines(hero* lead)
{
    const bool ready = trainerStack(lead,eCreatureBallista,1) && trainerStack(lead,eCreatureAmmoCart,2) &&
                       trainerStack(lead,eCreatureCatapult,3);
    check(ready,"TrainerX also adds the Ballista, Cart and Catapult as troops");
    if (!ready)
        return;
    lead->Level = 8;
    lead->SSLevel[eSecSkillSiegeBallistics] = eMasteryNone;
    lead->SSLevel[eSecSkillBattlefieldBallistics] = eMasteryAdvanced;
    lead->SetPrimarySkill(ePriSkillKnowledge,3);
    lead->mana = 17;
    const int base = 3*lead->id;
    Era::store(Era::MachineLevel,base,2);
    Era::store(Era::MachineLevel,base+1,3);
    Era::store(Era::MachineLevel,base+2,4);
    Era::store(Era::MachineDisabled,base,1);

    TestBattle match;
    combatManager& b = *match.battle;
    b.EventCell = NULL;
    b.Heroes[0] = lead;
    b.numArmies[0] = 4;
    b.autoCombatOn = 0;
    b.turn_number = 0;
    Era::machineStart(b);
    army* units = b.Armies[0];
    for (int i=0; i<4; ++i)
        units[i].Init(lead->heroArmy.armies[i],1,lead,COMBAT_ATTACKER,i,87+17*i,i);
    army& prey = b.Armies[1][0];
    prey.Init(eCreaturePikeman,20,NULL,COMBAT_DEFENDER,0,97,0);
    army& gun = units[1];
    army& cart = units[2];
    army& engine = units[3];
    static char old[] = "Old.";
    gun.sMonInfo.special_ability = old;
    gConfig.QuickCombat = 0;
    Era::settleMachines(b,false);
    gConfig.QuickCombat = 1;
    check(units[0].sMonInfo.hitPoints==250 && gun.sMonInfo.hitPoints==350 && cart.sMonInfo.hitPoints==130,
          "the hero's troop slots keep their levels even when the equipped Ballista stays home");
    check(engine.sMonInfo.hitPoints==850 && !Era::fieldCatapult(&engine),
          "a Catapult entered as a troop gains HP without becoming a field shooter");
    char hint[256] = "Inspect";
    Era::machineHover(b,gun.gridIndex,SELECT_ARMY_INFO,hint);
    check(strstr(hint,"level: 3") && gun.sMonInfo.special_ability &&
          strstr(gun.sMonInfo.special_ability,"Old.\n") && strstr(gun.sMonInfo.special_ability,"{350} Hit Points"),
          "the Ballista hover names its level and its window keeps the previous text");
    check(cart.sMonInfo.special_ability && strstr(cart.sMonInfo.special_ability,"{Restore up to 17 Spell Points.}") &&
          engine.sMonInfo.special_ability && strstr(engine.sMonInfo.special_ability,"{Fireball attack.}"),
          "the Cart displays the starting mana limit and even the troop Catapult advertises Fireball");

    b.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    check(Era::machineDamage(&gun,&prey,100,100,false)==180,
          "the level-three troop Ballista deals 180 percent damage with Advanced Artillery");
    prey.sMonInfo.speed = 2;
    Era::machineShot(&gun,&prey);
    check(prey.sMonInfo.speed==1,"the troop Ballista slows its target to a minimum of one");
    lead->mana = 5;
    Era::firstRound(b,0);
    check(lead->mana==5,"the Cart waits through round zero");
    b.turn_number = 1;
    Era::countRound(b);
    Era::machineRound(b);
    check(lead->mana==9,"the troop Cart restores four spell points");
    cart.numTroops = 0;
    cart.sMonInfo.attributes |= creatureDead;
    lead->mana = 16;
    b.turn_number = 2;
    Era::countRound(b);
    Era::machineRound(b);
    check(lead->mana==16,"a destroyed Cart stops restoring spell points");
    cart.numTroops = 1;
    cart.sMonInfo.attributes &= ~creatureDead;
    b.turn_number = 3;
    Era::countRound(b);
    Era::machineRound(b);
    check(lead->mana==17,"a restored Cart resumes recovery up to initial mana");
    Era::collectMachines(b,0);

    b.fortificationLevel = eFortificationFort;
    engine.sMonInfo.hitPoints = 500;
    gun.sMonInfo.hitPoints = 1;
    Era::machineStart(b);
    Era::settleMachines(b,false);
    check(gun.sMonInfo.hitPoints==350 && engine.sMonInfo.hitPoints==500,
          "a quick siege still upgrades the troop Ballista but leaves Catapult HP alone");
    Era::collectMachines(b,0);
    b.Heroes[0] = NULL;

    army& unled = b.Armies[1][1];
    b.numArmies[1] = 2;
    unled.Init(lead->heroArmy.armies[3],1,NULL,COMBAT_DEFENDER,1,80,3);
    gConfig.QuickCombat = 0;
    check(b.is_computer_action(&unled),"a garrison without a hero controls its Catapult automatically");
    gConfig.QuickCombat = 1;
}

static void catapultNames(hero* lead)
{
    Headless::trainerPrompts();
    TestBattle match;
    lead->heroArmy.Initialize();
    Era::Trainer dialog(NULL);
    dialog.who = lead;
    dialog.player = lead->playerOwner;
    const char* names[] = {akCreatureTypeTraits[eCreatureCatapult].m_name,"145","124"};
    for (int i=0; i<3; ++i) {
        Headless::silence();
        Headless::lines.push_back(Headless::TypedLine(names[i]));
        Headless::lines.push_back(Headless::TypedLine("1"));
        dialog.perform(Era::EditTroops);
        check(Headless::lines.empty(),"TrainerX accepts the Catapult and asks for its quantity");
    }
    Headless::silence();
    const armyGroup& troops = lead->heroArmy;
    const bool ready = troops.armies[0]==124 && troops.numTroops[0]==2 &&
                       troops.armies[1]==eCreatureCatapult && troops.numTroops[1]==1;
    check(ready,"typing Catapult and 124 gives one stack, while 145 selects the siege type");
    if (!ready)
        return;

    combatManager& b = *match.battle;
    b.EventCell = NULL;
    b.Heroes[0] = lead;
    b.numArmies[0] = 2;
    lead->Level = 8;
    lead->SSLevel[eSecSkillSiegeBallistics] = eMasteryNone;
    Era::machineStart(b);
    army& field = b.Armies[0][0];
    army& siege = b.Armies[0][1];
    field.Init(troops.armies[0],2,lead,COMBAT_ATTACKER,0,87,0);
    siege.Init(troops.armies[1],1,lead,COMBAT_ATTACKER,1,104,1);
    Era::settleMachines(b,false);
    char hint[256] = "Inspect";
    Era::machineHover(b,field.gridIndex,SELECT_ARMY_INFO,hint);
    char wallHint[256] = "Inspect";
    Era::machineHover(b,siege.gridIndex,SELECT_ARMY_INFO,wallHint);
    check(field.sMonInfo.hitPoints==500 && siege.sMonInfo.hitPoints==850 && strstr(hint,"level: 0") &&
          !strcmp(wallHint,"Inspect"),
          "only type 145 gets the level bonus and only 124 shows the Ballistics hint");
    Era::collectMachines(b,0);
    b.Heroes[0] = NULL;
}

static void stacks()
{
    catapultTable(500,2);
    hero* lead = gpGame->GetHero(eHeroGem);
    lead->initialize(eHeroGem);
    lead->playerOwner = 0;
    catapultControls(lead);
    lead->heroArmy.Initialize();
    const bool ready = trainerStack(lead,eCreatureFirstAidTent,0);
    check(ready,"TrainerX gives the army a First Aid Tent in its first troop slot");
    if (ready) {
        garrisonTent(lead);
        trainedMachines(lead);
    }
    catapultNames(lead);
    Era::endScenario();
    check(!Era::alternateCatapult(124) && !strcmp(akCreatureTypeTraits[124].m_sprite_name,"bad2"),
          "unloading option 54 restores the unused creature slot");
}

} // namespace MachineChecks
