// The last subscriber sees the first subscriber's applied changes and
// none from the failed request between them. Marks belong to each script.
static void checkStrikeOrder()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    battle.giNextActionGridIndex = 88;
    battle.gAdjacentIndex[87][COMBAT_DIRECTION_EAST] = 88;
    battle.gAdjacentIndex[88][COMBAT_DIRECTION_WEST] = 87;
    army& actor = battle.Armies[0][0];
    army& target = battle.Armies[1][0];
    actor.Init(eCreatureDragonFly, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    target.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 88, 0);
    int seed;
    for (seed = 0; seed < 1000; ++seed) {
        SRand(seed);
        if (Random(0, 99) < 20)
            break;
    }
    {
        const Era::StrikeFrame prior(&actor, &target, false, Era::StrikeOrdinary, 1);
        target.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 88, 0);
        SRand(seed);
        const int next = Random(0, 32767);
        SRand(seed);
        Era::meleeHit(actor, target);
        check(!target.get_spell_time(eSpellBerserk) && Random(0, 32767) == next,
              "Replacing the victim cancels a stale contact before its chance roll");
    }
    {
        const Era::StrikeFrame reply(&actor, &target, false, Era::StrikeCounter, 1);
        battle.currArmyGroup = battle.currControl = COMBAT_DEFENDER;
        SRand(seed);
        Era::meleeHit(actor, target);
        check(seed < 1000 && target.get_spell_time(eSpellBerserk) > 0 &&
              battle.get_current_army() == &target && battle.currControl == COMBAT_DEFENDER,
              "A Dragon Fly's counter can Berserk the target and return control to the acting stack");
        battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    }
    actor.Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    target.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 88, 0);
    actor.sMonInfo.hitPoints = target.sMonInfo.hitPoints = 100;
    actor.sMonInfo.damageLowBound = actor.sMonInfo.damageHighBound = 1;
    target.sMonInfo.damageLowBound = target.sMonInfo.damageHighBound = 1;
    actor.takeLuck();
    target.takeLuck();
    const int attackDefense = actor.sMonInfo.defenseSkill;
    const int defense = target.sMonInfo.defenseSkill;

    Headless::expectedReport = "strike_reject onBattleStrike: invalid strike changes";
    actor.do_attack(COMBAT_DIRECTION_EAST);
    check(actor.residualDamage > 0 && target.residualDamage > 0 &&
          target.sMonInfo.defenseSkill == defense + 1 + 2 + 3,
          "The preemptive strike and both ordinary strike listeners apply in order");
    check(Headless::expectedReport.empty() && !actor.Is(creatureDone) &&
          actor.sMonInfo.defenseSkill == attackDefense,
          "Overhealing the target also rejects the proposed changes to its attacker");
    Headless::expectedReport = "";
    check(target.Is(creatureDone) && !target.retaliationCount,
          "The listener after the rejection still ends the target's turn");

    const int original = Era::stackGeneration(target);
    {
        TestBattle inner;
        Era::FieldTraining training(NULL, NULL, NULL, false);
        combatManager& nested = *inner.battle;
        nested.currArmyGroup = nested.currControl = COMBAT_ATTACKER;
        nested.currArmyIndex = 0;
        army& next = nested.Armies[1][0];
        nested.Armies[0][0].Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
        next.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 88, 0);
        const int before = next.sMonInfo.defenseSkill;
        Era::afterHit(&nested.Armies[0][0], &next, true);
        check(Era::stackGeneration(next) != original && next.sMonInfo.defenseSkill == before + 5,
              "Another encounter has its own identities and can mark the same slots");
    }
    Era::afterHit(&actor, &target, true);
    check(Era::stackGeneration(target) == original && target.sMonInfo.defenseSkill == defense + 6,
          "The same two scripts retain their separate marks and original spawn in the enclosing battle");
    target.ResetRound();
    Era::afterHit(&actor, &target, true);
    check(target.sMonInfo.defenseSkill == defense + 11 && target.Is(creatureDone),
          "Both subscribers regain their changes when the target starts a new round");

    Era::BattleActor spent;
    Era::snapshotActor(spent, &target);
    check(Era::matchesActor(spent, &target), "A fresh snapshot matches its original creature");
    target.Init(eCreaturePikeman, 2, NULL, COMBAT_DEFENDER, 0, 88, 0);
    check(!Era::matchesActor(spent, &target), "A same-slot replacement has a new identity");
    check(!Era::strikeResponse(&actor, &target, false),
          "A later listener can decline a preemptive strike granted by the first");
    Era::afterHit(&actor, &target, true);
    check(target.sMonInfo.defenseSkill == defense + 5, "A new occupant inherits neither mark");

    for (int pass = 0; pass < 3; ++pass) {
        const int enabled = pass != 1;
        Era::changeModuleSetting("strike_follow", enabled);
        actor.Init(eCreatureBoar, 20, NULL, COMBAT_ATTACKER, 0, 87, 0);
        target.Init(eCreatureBattleDwarf, 2, NULL, COMBAT_DEFENDER, 0, 90, 0);
        const int before = actor.sMonInfo.defenseSkill;
        const int first = target.sMonInfo.defenseSkill;
        Era::afterHit(&actor, &target, false);
        check(actor.sMonInfo.defenseSkill == before + enabled * first && target.Is(creatureDone) &&
              !target.retaliationCount && target.sMonInfo.defenseSkill == first + 2,
              "The current setting controls a listener between the Boar stun and Dwarf reinforcement");
    }
    actor.Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
    target.Init(eCreaturePikeman, 10, NULL, COMBAT_DEFENDER, 0, 88, 0);

    check(Era::stackDamage(&actor, &target, 20, true, true) == 50,
          "The estimate applies both independent changes to the same original damage");
    Headless::expectedReport = "strike_reject onBattleDamage: invalid damage request";
    check(Era::stackDamage(&actor, &target, 20, true, false) == 50 && Headless::expectedReport.empty(),
          "The live hit keeps the earlier amount and rejects the invalid sound with the proposed zero");
    Headless::expectedReport = "";
    for (int repeat = 0; repeat < 2; ++repeat)
        check(Era::stackDamage(&actor, &target, 20, true, true) == 70,
              "Estimates see both accepted cells only in their owner and never spend or inherit a rejected edit");
    bool lands = false;
    check(Era::physicalDamage(&actor, &target, 11, true, false, lands) == 0 && lands,
          "Changing damage to zero still makes contact");
    check(Era::physicalDamage(&actor, &target, 12, true, false, lands) == 12 && !lands,
          "Stopping contact preserves the reported damage");

    actor.spellInfluence[eSpellBloodLust] = 3;
    target.spell_level[eSpellProtectionFromFire] = eMasteryAdvanced;
    bool stopped = false, blind = false;
    const int armor = target.sMonInfo.defenseSkill;
    int amount = Era::physicalImpact(Era::PhysicalContact, actor, target, 13, true, false, stopped);
    check(stopped && amount == 21 && target.sMonInfo.defenseSkill == armor + 2,
          "The contact rule sees the attacker's duration and the defender's protection rank");
    amount = Era::physicalImpact(Era::PhysicalReaction, actor, target, amount, true, false, stopped, NULL, &blind);
    check(stopped && blind && amount == 22,
          "A fresh reaction sees the stopped contact and can defer Blind to the actual hit");
    Headless::expectedReport = "strike_follow onBattleDamage: invalid damage request";
    Era::physicalImpact(Era::PhysicalSecondary, actor, target, amount, true, false, stopped);
    check(Headless::expectedReport.empty() && target.sMonInfo.defenseSkill == armor + 2,
          "An adventure spell rejects the accompanying secondary stat change");
    Headless::expectedReport = "";
    actor.spellInfluence[eSpellBloodLust] = 0;
    target.spell_level[eSpellProtectionFromFire] = eMasteryNone;

    Era::BattleImpact hit;
    Era::snapshotImpact(hit, NULL, &target);
    check(!hit.source.stack.generation && !hit.source.stack.life && hit.source.hero == -1 &&
          hit.source.stack.side == -1 && hit.target.stack.generation && hit.distance == -1,
          "An absent source cannot impersonate the first stack on the battlefield");
    {
        const Era::StrikeFrame order(&actor, &target, true, Era::StrikeOrdinary, 2);
        {
            const Era::StrikeFrame reply(&target, &actor, false, Era::StrikeCounter, 1);
            Era::snapshotImpact(hit, &target, &actor);
            check(!hit.ranged && hit.role == Era::StrikeCounter && hit.ordinal == 1 && hit.hex == 87,
                  "A nested answer carries its own contact and ordinal");
        }
        Era::snapshotImpact(hit, &actor, &target);
        check(hit.ranged && hit.role == Era::StrikeOrdinary && hit.ordinal == 2 && hit.hex == 88,
              "The parent volley resumes with its original target");
    }

    if (Era::unitAvailable(eCreatureEarthMessenger)) {
        battle.IsHuman[0] = true;
        battle.numArmies[0] = 2;
        army& victim = battle.Armies[0][1];
        actor.Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 85, 0);
        victim.Init(eCreaturePikeman, 1, NULL, COMBAT_ATTACKER, 1, 120, 1);
        target.Init(eCreatureEarthMessenger, 12, NULL, COMBAT_DEFENDER, 0, 88, 0);
        Era::actionSetup(battle, type_point(3,3,0));
        const int first = target.sMonInfo.defenseSkill;
        Era::afterHit(&actor, &target, true);
        check(target.sMonInfo.defenseSkill == first + 5, "Both subscribers mark the original Metamorph");
        const int identity = Era::stackGeneration(target);
        battle.currArmyGroup = battle.currControl = COMBAT_DEFENDER;
        victim.Damage(victim.sMonInfo.hitPoints);
        battle.PowEffect(eSpellEffectNone, 0);
        Era::transform(&target, &victim);
        check(target.armyType == eCreaturePikeman && Era::stackGeneration(target) == identity,
              "Copying the fallen Pikeman retains the Metamorph's original spawn");
        battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
        const int changed = target.sMonInfo.defenseSkill;
        Era::afterHit(&actor, &target, true);
        check(target.sMonInfo.defenseSkill == changed, "The new shape cannot claim either round bonus again");
        target.ResetRound();
        Era::afterHit(&actor, &target, true);
        check(target.sMonInfo.defenseSkill == changed + 5, "The new shape regains both bonuses next round");
        Era::restoreForms(battle);
    }
}
