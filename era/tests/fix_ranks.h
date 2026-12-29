#include "era_changes.h"

namespace FixRanks {

// A repeat restores the ledger and the troops separately. The discarded
// action must not survive the first turn or the final transfer.
static void replay(hero& left)
{
    TestBattle context;
    combatManager& b = *context.battle;
    b.Heroes[0] = &left;
    b.IsHuman[0] = 1;
    left.playerOwner = 0;
    armyGroup& troops = left.heroArmy;
    troops.Initialize();
    troops.Add(eCreaturePikeman, 10, 0);
    Era::setTraining(troops, 0, 300);
    armyGroup guards;
    guards.Initialize();
    guards.Add(eCreaturePikeman, 3, 0);
    Era::resetRanks();
    Era::FieldTraining training(&left, NULL, NULL, true);
    Era::Rematch rematch(&left, &troops, -1, NULL, NULL, &guards);
    army& actor = b.Armies[0][0];
    army& victim = b.Armies[1][0];
    actor.Init(eCreaturePikeman, 10, &left, COMBAT_ATTACKER, 0, 87, 0);
    int cap;
    for (int attempt = 0; attempt < 2; ++attempt) {
        victim.Init(eCreaturePikeman, 3, NULL, COMBAT_DEFENDER, 0, 97, 0);
        Era::prepareRank(actor, &troops);
        Era::rewardAction(true);
        Era::measureAction(&actor, COMBAT_ACTION_ARMY_MELEE_ATTACK, 97);
        --victim.numTroops;
        Era::rewardAction(true);
        check(Era::training(troops, 0, cap) == 500, "Only the new attempt's kill trains the ten Pikemen");
        Era::measureAction(&actor, COMBAT_ACTION_ARMY_MELEE_ATTACK, 97);
        --victim.numTroops;
        Era::answerResults(Era::FightAgain);
        check(rematch.again(), "A second attempt can also be replayed");
        training.retry();
        Era::prepareRank(actor, &troops);
        Era::rewardAction(true);
        check(Era::training(troops, 0, cap) == 300, "A retry discards earned XP and the pending last blow");
    }
    training.finish(false);
    check(Era::training(troops, 0, cap) == 300, "Ending a replay without a kill leaves the initial experience");
    Era::resetRanks();
}

static void attempts(hero& left)
{
    using namespace Era;
    TestBattle parent;
    combatManager& b = *parent.battle;
    left.playerOwner = 0;
    b.Heroes[0] = &left;
    b.IsHuman[0] = 1;
    armyGroup& troops = left.heroArmy;
    troops.Initialize();
    troops.Add(eCreaturePikeman,10,0);
    setTraining(troops,0,2000);
    FieldTraining battle(&left,NULL,NULL,true);
    army& actor = b.Armies[0][0];
    army& victim = b.Armies[1][0];
    actor.Init(eCreaturePikeman,10,&left,COMBAT_ATTACKER,0,87,0);
    victim.Init(eCreaturePikeman,4,NULL,COMBAT_DEFENDER,0,97,0);
    prepareRank(actor,&troops);
    const int generation = stackGeneration(actor);
    measureAction(&actor,COMBAT_ACTION_ARMY_CAST_SPELL,87);
    --victim.numTroops;
    {
        TestBattle inner;
        FieldTraining child(NULL,NULL,NULL,false);
        army& next = inner.battle->Armies[0][0];
        next.Init(eCreaturePikeman,1,NULL,COMBAT_ATTACKER,0,87,0);
        check(stackGeneration(next)!=generation && !currentRank(next),
              "Nested battles start with their own untrained occupants");
        rewardAction(true);
    }
    check(stackGeneration(actor)==generation && currentRank(actor)==2,
          "The parent formation and its rank survive a nested battle");
    rewardAction(false);
    rewardAction(false);
    int cap;
    check(training(troops,0,cap)==2200,
          "A self-targeted action earns the enemy loss once across a nested battle");
    measureAction(&actor,COMBAT_ACTION_ARMY_MELEE_ATTACK,97);
    --victim.numTroops;
    actor.Init(eCreaturePikeman,10,&left,COMBAT_ATTACKER,0,87,0);
    rewardAction(true);
    check(stackGeneration(actor)!=generation && !currentRank(actor) && training(troops,0,cap)==2200,
          "A replacement summon cannot inherit its predecessor's rank or unclaimed kill");
    troops.Dismiss(0);
    troops.Add(eCreaturePikeman,10,0);
    setTraining(troops,0,17);
    battle.finish(false,0);
    check(training(troops,0,cap)==17,
          "An army slot refilled before settlement keeps the new troops' own experience");
    troops.Dismiss(0);
}

static void garrison(hero& left)
{
    const int size = gpGame->townPool.size();
    gpGame->townPool.resize(size + 1);
    town& city = gpGame->townPool[size];
    city.garrisonHero = city.occupyingHero = eHeroNone;
    armyGroup& troops = city.ownTroops();
    troops.Initialize();
    troops.Add(eCreaturePikeman, 10, 0);
    troops.Add(eCreatureHalberdier, 10, 5);
    troops.Add(eCreatureCrusader, 10, 6);
    Era::TroopSlot townView[7];
    check(Era::snapshotArmy(townView, troops) && townView[5].role == Era::ArmyRoleTown &&
          townView[5].army == size && townView[5].slot == 5,
          "A town roster binds to the actual garrison slot without a hero");
    for (int pass = 0; pass < 2; ++pass) {
        left.playerOwner = 0;
        Era::setTraining(troops, 0, 100);
        Era::setTraining(troops, 5, 550);
        Era::setTraining(troops, 6, 660);
        Era::FieldTraining training(&left, NULL, &city, true);
        left.playerOwner = -1;
        if (pass)
            troops.Dismiss(6);
        for (int i = 0; i < 7; ++i)
            Era::clearRank(troops, i);
        training.finish(false);
        int cap;
        check(Era::training(troops, 0, cap) == 100 && Era::training(troops, 5, cap) == 550 &&
              Era::training(troops, 6, cap) == (pass ? 0 : 660),
              "The defending town keeps slot five with slot three empty and never overwrites slot zero");
    }
    city.playerOwner = 0;
    Era::snapshotArmy(townView, troops);
    int delta[7] = {-9,0,0,0,0,-10,0};
    Era::PendingArmy change;
    check(!change.resize(troops,townView,delta) && troops.numTroops[0]==10,
          "Town losses cannot empty a second stack or partially apply the first loss");
    delta[5] = 10;
    city.playerOwner = 1;
    check(!change.resize(troops,townView,delta), "A captured town rejects the old owner's troop changes");
    city.playerOwner = 0;
    if (change.resize(troops,townView,delta))
        change.apply();
    int cap;
    check(troops.numTroops[0]==1 && troops.numTroops[5]==20 && Era::training(troops,0,cap)==100 &&
          Era::training(troops,5,cap)==275, "The town's lone survivor keeps its rank and new troops share the veterans' experience");
    gpGame->townPool.resize(size);
}

static void casualties(hero& left)
{
    left.playerOwner = 0;
    left.moraleBonus = 0;
    left.SSLevel[eSecSkillDiplomacy] = left.SSLevel[eSecSkillLuck] = eMasteryNone;
    armyGroup& troops = left.heroArmy;
    troops.Initialize();
    troops.Add(eCreatureAngel, 2, 0);
    troops.Add(eCreatureDevil, 2, 1);
    Era::setTraining(troops, 0, 100);
    Era::setTraining(troops, 1, 150);
    SRand(14);
    Era::relationsMorning(0);
    int cap;
    check(troops.numTroops[0] == 1 && troops.numTroops[1] == 1 &&
          Era::training(troops, 0, cap) == 100 && Era::training(troops, 1, cap) == 150,
          "The morning camp fight removes one Angel and one Devil without concentrating their experience");
    Era::EditDialogResult edit = {0};
    edit.command = Era::EditStack;
    edit.index = 0;
    edit.value = 2;
    check(Era::trainerAction(&left,NULL,NULL,edit,false) && Era::training(troops,0,cap) == 50,
          "An Angel added after the camp fight shares the survivor's hundred points");
    edit.value = 1;
    check(Era::trainerAction(&left,NULL,NULL,edit,false) && Era::training(troops,0,cap) == 50,
          "A troop reduction in the trainer keeps the same points per Angel");
}

// A script can add a spell after a locked table row. Use a temporary
// table with known increments to check what a promotion may change.
static void promotion(hero& left)
{
    TestBattle context;
    combatManager& b = *context.battle;
    left.playerOwner = 0;
    b.Heroes[0] = &left;
    b.IsHuman[0] = 1;
    const TCreatureType kind = eCreatureLightCrossbowman;
    Era::Talent* table = const_cast<Era::Talent*>(Era::talents(kind));
    Era::Talent saved[Era::TALENTS];
    memcpy(saved, table, sizeof(saved));
    const Era::Talent rows[Era::TALENTS] = {
        {'A', '+', {0, 2, 2}}, {'O', '+', {0, 1, 1}}, {'P', '+', {0, 1, 1}}, {'R', '+', {0, 1, 1}},
        {'s', eSpellToughSkin, {0, 0, 0}}, {'s', eSpellProtectionFromFire, {0, 1, 1}}
    };
    memcpy(table, rows, sizeof(rows));
    armyGroup& troops = left.heroArmy;
    troops.Initialize();
    troops.Add(kind, 10, 0);
    Era::setTraining(troops, 0, 1950);
    Era::resetRanks();
    Era::FieldTraining training(&left, NULL, NULL, true);
    army& actor = b.Armies[0][0];
    army& victim = b.Armies[1][0];
    actor.Init(kind, 10, &left, COMBAT_ATTACKER, 0, 87, 0);
    victim.Init(eCreaturePikeman, 3, NULL, COMBAT_DEFENDER, 0, 97, 0);
    actor.sMonInfo.m_numSpells = 3;
    actor.retaliationCount = 2;
    Era::prepareRank(actor, &troops);
    actor.sMonInfo.attackSkill += 7;
    const int health = actor.sMonInfo.hitPoints;
    const int attack = actor.sMonInfo.attackSkill;
    const int shots = actor.sMonInfo.numShots;
    --actor.sMonInfo.numShots;
    --actor.sMonInfo.m_numSpells;
    --actor.retaliationCount;
    Era::measureAction(&actor, COMBAT_ACTION_ARMY_SHOOT_ATTACK, 97);
    --victim.numTroops;
    Era::rewardAction(false);
    if (!modFile("WoG", "hmm35wog.pac")) {
        check(Era::currentRank(actor) == 1 && actor.sMonInfo.attackSkill == attack &&
              actor.sMonInfo.hitPoints == health + 1 && actor.sMonInfo.numShots == shots - 1 &&
              actor.sMonInfo.m_numSpells == 2 && actor.retaliationCount == 1,
              "Without the WoG table the Archer earns one hit point and keeps spent actions spent");
    } else {
        check(Era::currentRank(actor) == 1 && actor.sMonInfo.attackSkill == attack + 2 &&
              actor.sMonInfo.numShots == shots && actor.sMonInfo.m_numSpells == 3 && actor.retaliationCount == 2,
              "Promotion adds only earned values to a buffed Archer with spent shots, casts and answers");
        check(!actor.spellInfluence[eSpellToughSkin] && actor.spellInfluence[eSpellProtectionFromFire] == 999,
              "A locked Stone Skin line leaves the following Protection from Fire available");
        actor.spellInfluence[eSpellProtectionFromFire] = 3;
        Era::guardRank(actor, 2, true);
        check(actor.spellInfluence[eSpellProtectionFromFire] == 3 && actor.sMonInfo.attackSkill == attack + 2,
              "Another promotion cannot renew an existing rank spell or duplicate the attack bonus");
    }
    memcpy(table, saved, sizeof(saved));
    Era::resetRanks();
}

static void guardForm()
{
    TestBattle context;
    combatManager& b = *context.battle;
    b.IsHuman[0] = 1;
    b.currArmyGroup = COMBAT_DEFENDER;
    b.currArmyIndex = 0;
    Era::resetRanks();
    Era::FieldTraining training(NULL, NULL, NULL, true);
    army& actor = b.Armies[1][0];
    army& victim = b.Armies[0][0];
    actor.Init(eCreatureEarthMessenger, 4, NULL, COMBAT_DEFENDER, 0, 97, 0);
    victim.Init(eCreaturePikeman, 1, NULL, COMBAT_ATTACKER, 0, 87, 0);
    Era::guardRank(actor, 3, true);
    Era::actionSetup(b, type_point(3, 3, 0));
    const int generation = Era::stackGeneration(actor);
    victim.numTroops = 0;

    // An obsolete position must not consume the actor or a draw.
    const int hex = actor.gridIndex;
    actor.gridIndex = victim.gridIndex;
    Era::transform(&actor, &victim);
    check(actor.armyType == eCreatureEarthMessenger && actor.numTroops == 4,
          "The last occupant cannot transform at another stack's hex");
    actor.gridIndex = hex;
    Era::transform(&actor, &victim);
    check(actor.armyType == eCreaturePikeman && Era::stackGeneration(actor) == generation &&
          Era::currentRank(actor) == 3 && Era::rankCreature(actor) == eCreatureEarthMessenger,
          "A neutral Metamorph keeps rank three through a change of shape");
    actor.Init(eCreaturePikeman, 1, NULL, COMBAT_DEFENDER, 0, hex, -1);
    check(Era::stackGeneration(actor) != generation && !Era::currentRank(actor) &&
          Era::rankCreature(actor) == eCreaturePikeman,
          "A later summon in the same slot inherits neither a shape nor a guard rank");
    Era::resetRanks();
}

static void forms()
{
    if (!Era::unitAvailable(eCreatureEarthMessenger))
        return;
    for (int id = 0; id < 2; ++id) {
        TestBattle context;
        combatManager& b = *context.battle;
        hero& left = *gpGame->GetHero(THeroID(id));
        left.playerOwner = 0;
        b.Heroes[0] = &left;
        b.IsHuman[0] = 1;
        b.currArmyGroup = COMBAT_ATTACKER;
        b.currArmyIndex = 0;
        armyGroup& troops = left.heroArmy;
        troops.Initialize();
        troops.Add(eCreatureEarthMessenger, 10, 0);
        Era::setTraining(troops, 0, 100);
        Era::resetRanks();
        Era::FieldTraining training(&left, NULL, NULL, true);
        army& actor = b.Armies[0][0];
        army& victim = b.Armies[1][0];
        actor.Init(eCreatureEarthMessenger, 10, &left, COMBAT_ATTACKER, 0, 87, 0);
        victim.Init(eCreaturePikeman, 1, NULL, COMBAT_DEFENDER, 0, 97, 0);
        Era::prepareRank(actor, &troops);
        Era::actionSetup(b, type_point(3, 3, 0));
        victim.numTroops = 0;
        Era::transform(&actor, &victim);
        check(actor.armyType == eCreaturePikeman, "First copy a Pikeman before losing troops");
        actor.numTroops -= 2 * akCreatureTypeTraits[eCreatureEarthMessenger].hitPoints /
                           akCreatureTypeTraits[eCreaturePikeman].hitPoints;
        victim.armyType = eCreatureHalberdier;
        Era::transform(&actor, &victim);
        check(actor.armyType == eCreatureHalberdier && actor.numTroops == actor.origNumTroops,
              "The Halberdier shape has taken no new casualties");
        Era::restoreForms(b);
        int limit;
        check(actor.armyType == eCreatureEarthMessenger && actor.origNumTroops == 10 && actor.numTroops == 8 &&
              Era::training(troops, 0, limit) == 100,
              "Heroes zero and one recover eight Metamorphs with their original hundred points");
        Era::resetRanks();
    }
    guardForm();
}

static void frightenedShot()
{
    TestBattle context;
    combatManager& b = *context.battle;
    b.Heroes[0] = gpGame->GetHero(eHeroGem);
    b.Heroes[1] = gpGame->GetHero(eHeroSolmyr);
    b.Heroes[0]->playerOwner = 0;
    b.Heroes[1]->playerOwner = b.iPlayer[1] = 1;
    b.IsLocalHuman[0] = true;
    b.currArmyGroup = b.currControl = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    b.numArmies[1] = 2;
    army& shooter = b.Armies[0][0];
    army& front = b.Armies[1][0];
    army& back = b.Armies[1][1];
    shooter.Init(eCreatureHeavyCrossbowman, 50, b.Heroes[0], COMBAT_ATTACKER, 0, 87, 0);
    front.Init(eCreaturePikeman, 100, b.Heroes[1], COMBAT_DEFENDER, 0, 89, 0);
    back.Init(eCreaturePikeman, 100, b.Heroes[1], COMBAT_DEFENDER, 1, 90, 1);
    const int armor = front.sMonInfo.defenseSkill;
    Era::store(Era::Achievements, eHeroSolmyr * 16 + Era::Slayer, 2);
    b.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    b.giNextActionGridIndex = front.gridIndex;
    SRand(14);
    Era::actionScripts(b);
    check(shooter.Is(creatureDone) && b.giNextActionGridIndex == combatManager::INVALID_HEX_INDEX &&
          front.sMonInfo.defenseSkill == armor && front.numTroops == 100 && !front.residualDamage &&
          back.numTroops == 100 && !back.residualDamage,
          "Slayer fright cancels the bolt, both hits and the defense penalty");
    Era::afterAction(b);
    Era::store(Era::Achievements, eHeroSolmyr * 16 + Era::Slayer, 0);
}

static void blocks(army& target)
{
    Era::Talent* table = const_cast<Era::Talent*>(Era::talents(eCreaturePikeman));
    Era::Talent saved[Era::TALENTS];
    memcpy(saved, table, sizeof(saved));
    memset(table, 0, sizeof(saved));
    table[0].kind = 'B';
    table[0].detail = '=';
    table[0].level[0] = 100;
    int damage = 100;
    check(!Era::landed(&target, damage) && !damage && Era::blockedReport(&target) &&
          !Era::blockedReport(&target),
          "A fully blocked hundred damage reports zero and suppresses only its own hit message");
    table[0].kind = 'L';
    table[0].detail = 200;
    table[0].level[0] = 50;
    damage = 100;
    check(Era::landed(&target, damage) && damage == 50 && !Era::blockedReport(&target),
          "A partial block passes its remaining fifty damage to later effects");
    table[0].kind = 0;
    target.sMonInfo.attributes |= creatureClone;
    damage = 0;
    Era::strike(target, damage);
    check(!target.numTroops, "An actual zero-damage hit still breaks a clone");
    memcpy(table, saved, sizeof(saved));
}

static void claws(army& actor, army& target)
{
    target.sMonInfo.defenseSkill = 100;
    const TCreatureType kinds[] = {eCreatureYoungBehemoth, eCreatureAncientBehemoth, eCreatureGhostBehemoth};
    const int left[] = {60, 20, 0};
    for (int i = 0; i < 3; ++i) {
        actor.Init(kinds[i], 1, NULL, COMBAT_ATTACKER, 0, 87, 0);
        Era::henchRank(actor, 0, 6);
        const int ordinary = i == 2 ? 100 : left[i];
        check(Era::creatureArmor(&actor, &target, ordinary) == left[i] &&
              Era::creatureArmor(&actor, &target, 0) == 0,
              "A banner never weakens Young, Ancient or Ghost Behemoth claws");
    }
    Era::resetRanks();
}

static void deathBlows(army& actor, army& target)
{
    actor.Init(eCreatureBlackLord, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    target.sMonInfo.defenseSkill = 5;
    const int ranks[] = {0, 1, 10};
    const int odds[] = {20, 28, 100};
    for (int i = 0; i < 3; ++i) {
        if (ranks[i])
            Era::guardRank(actor, ranks[i], true);
        check(Era::deathBlow(&actor) == odds[i], "Dread Knight rank chances are twenty, twenty-eight and a hundred");
        const int wanted = i == 2 ? 100 : 25;
        int seed = 0;
        for (; seed < 1000; ++seed) {
            SRand(seed);
            if (SRandom(1, 100) == wanted)
                break;
        }
        i32 fire = 0;
        const i32 normal = actor.adjust_damage(&target, 1000, false, true, 0, &fire);
        SRand(seed);
        check(seed < 1000 && actor.adjust_damage(&target, 1000, false, false, 0, &fire) == (i ? 2 : 1) * normal,
              "Roll twenty-five crosses the first Death Blow threshold and roll one hundred works at rank ten");
    }
    Era::resetRanks();
}

static void strikes()
{
    if (!Era::unitAvailable(eCreatureHellSteed))
        return;
    TestBattle context;
    combatManager& b = *context.battle;
    b.currArmyGroup = b.currControl = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    army& actor = b.Armies[0][0];
    army& target = b.Armies[1][0];
    Era::resetRanks();
    actor.Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    target.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 97, 0);
    blocks(target);
    target.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 97, 0);
    claws(actor, target);
    deathBlows(actor, target);
    actor.Init(eCreatureEfreet, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    check(Era::hatred(&actor, eCreatureGenie, true) == 0, "The Efreet versus Genie row starts at zero");
    Era::guardRank(actor, 6, true);
    check(Era::hatred(&actor, eCreatureGenie, true) == 10, "The Efreet versus Genie row reaches ten percent at rank six");
    Era::guardRank(actor, 10, true);
    check(Era::hatred(&actor, eCreatureGenie, true) == 50, "The Efreet versus Genie row reaches fifty percent at rank ten");
    Era::resetRanks();
    actor.Init(eCreatureArchDevil, 1, NULL, COMBAT_ATTACKER, 0, 87, 0);
    Era::guardRank(actor, 10, true);
    target.numTroops = 0;
    Era::talentHit(actor, &target);
    check(!target.numSpellInfluences, "A dead target receives no post-hit spell");
    target.Init(eCreatureBlackDragon, 1, NULL, COMBAT_DEFENDER, 0, 97, 0);
    SRand(14);
    Era::talentHit(actor, &target);
    check(!target.spellInfluence[eSpellBerserk], "A Black Dragon resists the Arch Devil's post-hit Berserk");
    target.Init(eCreaturePikeman, 100, NULL, COMBAT_DEFENDER, 0, 97, 0);
    SRand(14);
    Era::talentHit(actor, &target);
    check(target.spellInfluence[eSpellBerserk], "The Arch Devil's rank spell reaches the living strike target");
    Era::resetRanks();
    actor.Init(eCreatureHellSteed, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    b.RemoveArmyFromGrid(target);
    target.Init(eCreaturePikeman, 100, NULL, COMBAT_DEFENDER, 0, 1, 0);
    actor.castAfterHit(true, &target);
    check(b.Obstacles.empty(), "A ranged attack cannot raise the Hell Steed's wall");
    actor.castAfterHit(false, &target);
    check(b.Obstacles.size() == 1 && b.Obstacles[0].grid_index == 1 &&
          (b.cell[1].attributes & hexcell::IS_FIREWALL),
          "A Hell Steed striking the top row places only the on-board Fire Wall hex");
    while (!b.Obstacles.empty()) {
        b.RemoveObstacle(b.Obstacles.size() - 1);
        b.Obstacles.pop_back();
    }
}

static void boars()
{
    TestBattle context;
    combatManager& b = *context.battle;
    b.currArmyGroup = b.currControl = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    army& actor = b.Armies[0][0];
    army& target = b.Armies[1][0];
    actor.Init(eCreatureBoar, 20, NULL, COMBAT_ATTACKER, 0, 87, 0);
    target.Init(eCreaturePikeman, 2, NULL, COMBAT_DEFENDER, 0, 97, 0);
    for (int state = 0; state < 8; ++state) {
        actor.retaliationCount = state & 1;
        target.retaliationCount = (state >> 1) & 1;
        const bool acted = (state & 4) != 0;
        if (acted)
            target.sMonInfo.attributes |= creatureDone;
        else
            target.sMonInfo.attributes &= ~creatureDone;
        const bool rolls = !acted || target.retaliationCount > 0;
        SRand(14);
        if (rolls)
            Random(0, 99);
        const int next = Random(0, 32767);
        SRand(14);
        Era::afterHit(&actor, &target, false);
        check(target.Is(creatureDone) && !target.retaliationCount && Random(0, 32767) == next,
              "Only a remaining turn or answer on the Boar's target calls for a stun roll");
    }
    target.sMonInfo.attributes &= ~creatureDone;
    actor.numTroops = target.numTroops = 1;
    actor.sMonInfo.hitPoints = 1;
    target.sMonInfo.hitPoints = 101;
    SRand(14);
    Era::afterHit(&actor, &target, false);
    check(!target.Is(creatureDone) && Random(0, 99) == 0,
          "One health against a hundred and one has no chance to stun and takes no draw");
}

// A proposal is tied to one snapshot and cannot outlive an occupant.
static void troopChanges(hero& left)
{
    using namespace Era;
    armyGroup& troops = left.heroArmy;
    left.playerOwner = 0;
    troops.Initialize();
    troops.Add(eCreaturePikeman, 10, 0);
    troops.Add(eCreatureAngel, 2, 1);
    clearRank(troops, 0);
    clearRank(troops, 1);
    clearRank(troops, 2);
    const int key = left.id * 7;
    setTraining(troops, 0, 1000);
    store(StackBanner, key, 3);
    store(BannerCount, key, 0);
    troops.numTroops[0] = 20;
    TroopSlot slots[7];
    check(snapshotArmy(slots, left) && slots[0].role == ArmyRoleHero && slots[0].army == left.id &&
          slots[0].slot == 0 && slots[0].owner == 0 && slots[0].generation > 0 &&
          slots[0].experience == 500 && slots[0].banner == 2 && slots[0].banners == 1 &&
          read(StackXP, key) == 1000 && read(StackCount, key) == 10 && !read(BannerCount, key),
          "A troop view reads diluted XP and one legacy banner without repairing the old save");
    armyGroup copy = troops;
    TroopSlot proxy[7];
    check(snapshotArmy(proxy, copy) && !proxy[0].generation && !proxy[0].experience &&
          proxy[0].role == ArmyRoleNone && proxy[0].banner == -1,
          "A temporary copy of a hero army has no slot authority or saved ranks");
    PendingArmy pending;
    TroopChange edits[7] = {{0}};
    edits[0].train = true;
    edits[0].experience = 29751;
    check(!pending.prepare(left.id, 0, slots, edits), "A training proposal cannot exceed the Pikeman reserve");
    edits[0].experience = 101;
    edits[1].replace = edits[1].upgrade = true;
    edits[1].unit = eCreaturePikeman;
    check(!pending.prepare(left.id, 0, slots, edits) && read(StackXP, key) == 1000,
          "An illegal Angel upgrade prevents the preceding XP change");
    edits[1].unit = eCreatureArchangel;
    check(pending.prepare(left.id, 0, slots, edits) && pending.rows() == 1 &&
          !read(BannerCount, key), "A legacy banner count reserves exactly one trailer row before commit");
    pending.apply();
    check(troops.armies[1] == eCreatureArchangel && read(StackXP, key) == 101 &&
          !pending.prepare(left.id, 0, slots, edits),
          "Authorized training and upgrade commit once and invalidate the old view");
    memset(edits, 0, sizeof(edits));
    snapshotArmy(slots, left);
    edits[0].replace = edits[0].upgrade = true;
    edits[0].unit = eCreatureHalberdier;
    troops.Dismiss(0);
    troops.Add(eCreaturePikeman, 20, 0);
    setTraining(troops, 0, 101);
    store(StackBanner, key, 3);
    store(BannerCount, key, 1);
    check(!pending.prepare(left.id, 0, slots, edits),
          "Refilling the same type, count, experience and banners changes the slot generation");
    snapshotArmy(slots, left);
    if (pending.prepare(left.id, 0, slots, edits))
        pending.apply();
    check(troops.armies[0] == eCreatureHalberdier && read(StackXP, key) == 75 &&
          read(StackBanner, key) == 3 && read(BannerCount, key) == 1,
          "A fresh upgrade proposal retains three quarters once and keeps the banner");
    snapshotArmy(slots, left);
    edits[0].upgrade = false;
    edits[0].unit = eCreaturePikeman;
    edits[0].count = -1;
    check(!pending.prepare(left.id, 0, slots, edits), "One proposal cannot resize and replace the same occupant");
    edits[0].count = 0;
    if (pending.prepare(left.id, 0, slots, edits))
        pending.apply();
    check(troops.armies[0] == eCreaturePikeman && read(StackXP, key) == 75 &&
          read(StackBanner, key) == 3 && troops.numTroops[0] == 20,
          "Scripted replacement keeps the complete stack and its equipment");
    memset(edits, 0, sizeof(edits));
    snapshotArmy(slots, left);
    edits[0].count = 10;
    check(pending.prepare(left.id, 0, slots, edits) && pending.rows() == 0 &&
          read(StackXP, key) == 75 && troops.numTroops[0] == 20,
          "Recruitment reserves the projected rows without changing the offered troops");
    edits[0].count = -15;
    pending.apply();
    check(read(StackXP, key) == 50 && troops.numTroops[0] == 30,
          "Only the approved reinforcement dilutes the trained stack");
    setTraining(troops, 0, 51);
    pending.apply();
    check(read(StackXP, key) == 51, "A consumed army proposal cannot overwrite later training");

    VisitStack offers[7] = {{0}};
    offers[0].kind = VisitUnitRetrain;
    offers[0].unit = eCreatureHalberdier;
    offers[0].count = 11;
    offers[1].kind = VisitUnitConvert;
    offers[1].unit = eCreaturePikeman;
    offers[1].count = 9;
    offers[2].kind = VisitUnitRecruit;
    offers[2].unit = eCreatureAngel;
    offers[2].count = 3;
    setTraining(troops, 1, 150);
    snapshotArmy(slots, left);
    check(pending.prepare(left.id, 0, slots, offers) && pending.rows() == -3,
          "A fresh conversion releases exactly the old stack's three training rows");
    troops.Add(eCreatureAngel, 3, 2);
    troops.Dismiss(2);
    check(!pending.prepare(left.id, 0, slots, offers) && !pending.rows(),
          "Reusing an empty slot during a visit invalidates the entire exchange");
    pending.apply();
    check(troops.numTroops[0] == 30 && read(StackXP, key+1) == 150 && !troops.numTroops[2],
          "A rejected exchange cannot apply a previously prepared offer");
    snapshotArmy(slots, left);
    if (pending.prepare(left.id, 0, slots, offers))
        pending.apply();
    check(troops.armies[0] == eCreatureHalberdier && troops.numTroops[0] == 11 &&
          read(StackXP, key) == 51 && read(StackBanner, key) == 3 &&
          troops.armies[1] == eCreaturePikeman && troops.numTroops[1] == 9 &&
          !read(StackType, key+1) && troops.armies[2] == eCreatureAngel && troops.numTroops[2] == 3,
          "Retrained veterans keep their standard while conversions and recruits start fresh");
    memset(offers, 0, sizeof(offers));
    snapshotArmy(slots, left);
    offers[0].kind = VisitUnitDismiss;
    check(!pending.prepare(left.id, 0, slots, offers), "A voluntary exchange cannot consume a banner");
    offers[1].kind = offers[2].kind = VisitUnitDismiss;
    check(!pending.prepare(left.id, 0, slots, offers, true),
          "A visit cannot dismiss every survivor even when the losses are involuntary");
    offers[1].kind = VisitUnitAdjust;
    offers[1].count = -8;
    if (pending.prepare(left.id, 0, slots, offers, true))
        pending.apply();
    check(!troops.numTroops[0] && !read(StackBanner, key) && troops.numTroops[1] == 1 &&
          !troops.numTroops[2], "Visit losses settle together and preserve the last survivor");
}

static void movement(hero& left)
{
    using namespace Era;
    hero& right = *gpGame->GetHero(eHeroGelu);
    armyGroup& source = left.heroArmy;
    armyGroup& target = right.heroArmy;
    const int a = left.id*7, b = right.id*7;
    int i;
    for (i=0; i<7; ++i) {
        source.Dismiss(i);
        target.Dismiss(i);
    }
    source.Add(eCreaturePikeman, 3, 0);
    target.Add(eCreaturePikeman, 5, 0);
    setTraining(source, 0, 12);
    setTraining(target, 0, 4);
    store(StackBanner, a, 3);
    store(StackBanner, b, 5);
    store(BannerCount, a, 3);
    store(BannerCount, b, 2);
    check(!source.Combine(0,target,0) && !target.Merge(&source) &&
          source.numTroops[0]==3 && target.numTroops[0]==5 && read(StackXP,a)==12 && read(StackXP,b)==4 &&
          read(BannerCount,a)==3 && read(BannerCount,b)==2,
          "Combining or merging five equipped banners leaves both armies untouched");
    SplitHint refused(source,0,target,0);
    check(!refused.confirm(source,0,target,0,8) && !refused.confirm(source,0,target,0,0) &&
          read(StackBanner,a)==3 && read(StackBanner,b)==5,
          "A complete split in either direction cannot discard a fifth banner");
    store(BannerCount,a,2);
    check(!refused.confirm(source,0,target,0,8),
          "An open split cannot reuse a changed banner offer");
    SplitHint approved(source,0,target,0);
    int x,y;
    approved.preview(0,8,x,y);
    check(x==0 && y==7 && source.Combine(0,target,0) && target.numTroops[0]==8 &&
          read(StackXP,b)==7 && read(StackBanner,b)==3 && read(BannerCount,b)==4 && !read(StackType,a),
          "Four banners combine once and the arriving stack chooses the order");
    source.Add(eCreaturePikeman,1,0);
    SplitHint stale(source,0,target,0);
    source.Dismiss(0);
    source.Add(eCreaturePikeman,1,0);
    check(!stale.confirm(source,0,target,0,9) && read(StackCount,b)==8,
          "A same-kind refill invalidates the split even at the original count");
    SplitHint owned(source,0,target,0);
    const int oldOwner=left.playerOwner;
    left.playerOwner=1;
    check(!owned.confirm(source,0,target,0,9),"A change of owner invalidates the open split");
    left.playerOwner=oldOwner;
    {
        RankTrade preview(target,NULL);
        const armyGroup original=target;
        target.Dismiss(0);
        target=original;
    }
    check(read(StackXP,b)==7 && read(BannerCount,b)==4,
          "A discarded computer trial never clears the live troops or their equipment");
    source.numTroops[0]=INT_MAX;
    check(!source.Combine(0,target,0) && !target.Merge(&source) && !target.Add(eCreaturePikeman,INT_MAX) &&
          source.numTroops[0]==INT_MAX && target.numTroops[0]==8 && read(StackCount,b)==8,
          "Overfull army counts reject the whole transfer without wrapping");
    source.numTroops[0]=1;
    for (i=1; i<7; ++i)
        target.Add(TCreatureType(i),1,i);
    source.Add(TCreatureType(7),1,1);
    check(!target.Merge(&source) && target.numTroops[0]==8 && source.numTroops[0]==1 &&
          source.numTroops[1]==1 && read(StackXP,b)==7 && read(BannerCount,b)==4,
          "An eighth creature kind cancels every earlier placement and rank transfer");
    const int previous = right.playerOwner;
    right.playerOwner = left.playerOwner;
    source.Add(TCreatureType(7),2,1);
    setTraining(source,1,90);
    setTraining(target,1,45);
    store(StackBanner,a+1,4);
    check(!displaceTroops(source,1,0,right,1,2) && !displaceTroops(source,1,2,right,1,1) &&
          source.numTroops[1]==3 && read(StackXP,b+1)==45,
          "A sender needs an empty return slot and the exact one-creature reserve");
    check(displaceTroops(source,1,2,right,1,2) && target.armies[1]==7 && target.numTroops[1]==2 &&
          read(StackXP,b+1)==90 && !read(StackBanner,b+1) && source.numTroops[1]==1 &&
          read(StackBanner,a+1)==4 && source.armies[2]==1 && read(StackXP,a+2)==45,
          "A partial transfer keeps the standard at home and brings back the displaced veterans");
    check(displaceTroops(source,2,2,right,2,1) && target.armies[2]==1 && read(StackXP,b+2)==45 &&
          source.armies[2]==2 && !read(StackXP,a+2),
          "A whole-stack exchange returns veterans to the exact vacated slot");
    right.playerOwner = previous;
    for (i=0; i<7; ++i) {
        source.Dismiss(i);
        target.Dismiss(i);
    }
}

static void dismissals()
{
    using namespace Era;
    hero& who = *gpGame->GetHero(eHeroGier);
    who.playerOwner = 0;
    armyGroup& group = who.heroArmy;
    group.Initialize();
    group.Add(eCreaturePikeman, 1, 0);
    group.Add(eCreatureCentaur, 2, 1);
    resetHench(who.id);
    const int key = who.id*7;
    setTraining(group, 0, 1000);
    check(dropOnStack(&who, 0, eArtifactWarlordsBanner), "Equip a solitary veteran before enlistment");
    store(BannerCount, key, 2);
    const StackSelection shown(&group, 0);
    RankSubject subject;
    subject.group = &group;
    subject.slot = 0;
    changeBanner(subject, 5);
    check(!shown.current(&group, 0) && shown.current(&group, 0, false),
          "A changed banner invalidates the old order while the creature window keeps its occupant");
    who.playerOwner = 1;
    check(!shown.current(&group, 0, false), "A new owner cannot accept the original dismissal");
    who.playerOwner = 0;
    for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
        who.clearBackpackSlot(i);
        who.add_to_backpack(type_artifact(eArtifactBootsOfSpeed), i);
    }
    check(!selectHench(&who, 0, true) && !dismissTroops(group, 0) && group.numTroops[0] == 1 &&
          read(BannerCount, key) == 2 && read(StackXP, key) == 1000,
          "A full backpack prevents dismissal or enlistment of an equipped veteran");
    who.clearBackpackSlot(5);
    check(!selectHench(&who, 0, true) && !dismissTroops(group, 0) && read(BannerCount, key) == 2 &&
          who.get_backpack(5).type == eArtifactNone,
          "A single gap cannot accept half the banners in a voluntary exchange");
    who.clearBackpackSlot(29);
    check(dismissTroops(group, 0) && !group.numTroops[0] && !read(StackBanner, key) &&
          who.get_backpack(5).type == eArtifactWarlordsBanner &&
          who.get_backpack(29).type == eArtifactWarlordsBanner && !read(StackXP, key),
          "Dismissal recovers both banners in actual backpack gaps before clearing the slot");
    group.Add(eCreaturePikeman, 1, 0);
    check(!shown.current(&group, 0, false), "A replacement Pikeman cannot accept the old dismissal");
    who.clearBackpackSlot(29);
    check(dropOnStack(&who, 0, eArtifactWarlordsBanner) && selectHench(&who, 0, true) &&
          who.get_backpack(29).type == eArtifactWarlordsBanner && !group.numTroops[0],
          "Enlistment returns a solitary recruit's banner to the free place");
}

// A v43 trailer can predate reconciliation of recruits, upgrades or
// dismissed stacks. Load it against the actual pools in both profiles.
static void restored()
{
    using namespace Era;
    startingPlayers();
    ::firstDay();
    hero& lead = *gpGame->GetHero(eHeroGier);
    hero& waiting = *gpGame->GetHero(eHeroGelu);
    lead.playerOwner = 0;
    waiting.playerOwner = -1;
    const int first = lead.id*7;
    const int reserve = waiting.id*7;
    armyGroup& troops = lead.heroArmy;
    troops.Initialize();
    for (int i=0; i<7; ++i) {
        troops.Add(eCreaturePikeman, 10, i);
        setTraining(troops,i,101);
    }
    store(StackBanner,first,4);
    store(BannerCount,first,0);
    store(BannerOrdersSaved,first+6,3);
    troops.numTroops[0] = 20;
    setTraining(troops,1,-1);
    troops.numTroops[1] = 3;
    troops.armies[2] = eCreatureAngel;
    troops.armies[3] = eCreatureHalberdier;
    troops.numTroops[3] = 20;
    troops.armies[4] = eCreatureWerewolf;
    store(StackBanner,first+4,3);
    store(BannerCount,first+4,2);
    store(StackType,first+5,INT_MIN);
    troops.armies[6] = eCreatureNone;
    troops.numTroops[6] = 0;
    store(StackXP,0xfffffe,17);
    store(StackType,0xffffff,eCreaturePikeman+1);
    store(StackCount,0xffffff,1);
    store(StackXP,0xffffff,12);
    waiting.heroArmy.Initialize();
    store(StackType,reserve,eCreatureGoblin+1);
    store(StackCount,reserve,5);
    store(StackXP,reserve,300);
    gpGame->minePool.resize(gpGame->minePool.size()+1);
    armyGroup& guards = gpGame->minePool.back().m_guards;
    guards.Initialize();
    guards.Add(eCreaturePikeman,5,0);
    setTraining(guards,0,500);
    guards.numTroops[0] = 10;
    const StackSelection prior(&guards,0);
    check(prior.current(&guards,0), "The offered mine guard is current before loading");
    {
        TGzFile save("rank-state.gz", "wb6");
        check(saveState(&save), "Save a sparse legacy stack ledger before reconciling its armies");
    }
    clearState();
    {
        TGzFile save("rank-state.gz", "rb");
        check(loadState(&save), "Restore legacy training with option 900 active");
    }
    int cap;
    check(read(StackXP,first)==50 && read(StackCount,first)==20 &&
          read(StackBanner,first)==4 && !read(BannerCount,first) &&
          read(StackXP,first+1)==-1 && read(StackCount,first+1)==3 &&
          training(guards,0,cap)==250 && !prior.current(&guards,0),
          "Restored recruits dilute once, losses keep the unsigned average and old offers expire");
    check(read(StackType,first+3)==eCreatureHalberdier+1 && read(StackXP,first+3)==37 &&
          read(StackXP,first+4)==101 && read(StackBanner,first+4)==3 && read(BannerCount,first+4)==2,
          "The loaded promotion retains three quarters before growth and the transformed stack keeps its banner");
    check(!read(StackType,first+2) && !read(StackXP,first+2) && !read(StackType,first+5) &&
          !read(StackType,first+6) && read(BannerOrdersSaved,first+6)==3 &&
          !read(StackXP,0xfffffe) && !read(StackType,0xffffff) && !read(StackXP,0xffffff),
          "Loading drops stale, malformed and empty rank records without touching saved banner orders");
    waiting.heroArmy.armies[0] = eCreaturePikeman;
    waiting.heroArmy.numTroops[0] = 3;
    waiting.playerOwner = 0;
    placedRanks(waiting);
    check(read(StackXP,reserve)==500, "An off-map hero still redistributes the saved troop total on arrival");
    gpGame->minePool.pop_back();
    {
        TGzFile save("rank-state.gz", "rb");
        check(beginScenario(true,"wog_neutral_units 2\n") && loadState(&save) &&
              read(StackXP,first)==101 && read(StackCount,first)==10 &&
              read(StackType,first+5)==INT_MIN && read(StackXP,0xfffffe)==17,
              "Temporary guard training leaves the dormant army ledger alone");
    }
}

static void awards()
{
    hero& left = *gpGame->GetHero(eHeroGier);
    replay(left);
    attempts(left);
    garrison(left);
    casualties(left);
    promotion(left);
    troopChanges(left);
    movement(left);
}

}
