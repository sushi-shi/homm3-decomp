// Expansion creatures in the absence of the optional creature balance scripts.
// Keep this profile distinct from the tests of Neutral Town and Enhanced Monsters.
static void checkExpansionTraits()
{
    // WoG's _MonAdd and the installed fixes to its table. The values below come
    // from the original's first-day creature dump, before any stack has acted.
    check(akCreatureTypeTraits[eCreatureIceElemental].level == 2 &&
          akCreatureTypeTraits[eCreatureMagmaElemental].level == 4 &&
          akCreatureTypeTraits[eCreatureEnergyElemental].level == 3,
          "The promoted elementals keep their base creatures' tiers");
    check(akCreatureTypeTraits[eCreatureGorynych].attributes == 0x800B048BUL &&
          akCreatureTypeTraits[eCreatureWarZealot].attributes == 0x9014 &&
          akCreatureTypeTraits[eCreatureDracolich].attributes == 0x8016148FUL,
          "WoG gives Gorynych king status, the War Zealot two attacks and the Dracolich area fire");
    bool vulnerable = !(akCreatureTypeTraits[eCreatureGhost].attributes & creatureImmuneToFireSpells);
    int id;
    for (id = eCreatureFireMessenger; id <= eCreatureWaterMessenger; ++id)
        vulnerable = vulnerable && !(akCreatureTypeTraits[id].attributes & creatureImmuneToFireSpells);
    check(vulnerable, "The Ghost and the Messengers lost the old fire immunity");
    const TCreatureTypeTraits& santa = akCreatureTypeTraits[eCreatureSantaGremlin];
    check(santa.baseFightValue == 500 && santa.AI_value == 200 && santa.growthRate == 1,
          "Santa Gremlin battle value, AI value and weekly growth");
    check(!strcmp(akCreatureTypeTraits[eCreatureArchDevil].special_ability,
                  "Teleportation. -1 enemy luck. No enemy retaliation. Hates angels.") &&
          !strcmp(akCreatureTypeTraits[eCreatureGhost].special_ability, "Flies. Attract dead souls."),
          "The Arch Devil and Ghost display the release's two ability overrides");
    bool commanders = true;
    for (id = eCreatureCommanderAttacker; id < eCreatureSylvanCentaur; ++id) {
        const TCreatureTypeTraits& t = akCreatureTypeTraits[id];
        const int town = (id - eCreatureCommanderAttacker) % kNumTownTypes;
        commanders = commanders && t.townType == town && t.level == 6 &&
            (t.attributes & (creatureFlyingArmy | creatureShootingArmy)) ==
                (creatureFlyingArmy | creatureShootingArmy) && t.numShots == 24;
    }
    check(commanders, "Both Commander rosters can fly and shoot as independent creatures");
}

// Monsters.cpp _SetUpBeforeBattle2 and _SetUpNewRound. Innate spells are
// renewed each round. The effects have exactly one entry on the stack.
static void checkInnateSpells()
{
    static const struct {
        TCreatureType unit;
        SpellID spell;
        TSkillMastery level;
    } effects[] = {
        {eCreatureLordOfThunder, eSpellAirShield, eMasteryExpert},
        {eCreatureSacredPhoenix, eSpellFireShield, eMasteryBasic},
        {eCreatureSacredPhoenix, eSpellSlayer, eMasteryExpert},
        {eCreatureFireMessenger, eSpellProtectionFromFire, eMasteryExpert},
        {eCreatureEarthMessenger, eSpellProtectionFromEarth, eMasteryExpert},
        {eCreatureWaterMessenger, eSpellProtectionFromWater, eMasteryExpert},
        {eCreatureAirMessenger, eSpellProtectionFromAir, eMasteryExpert},
        {eCreatureWarZealot, eSpellBacklash, eMasteryExpert},
        {eCreatureArcticSharpshooter, eSpellAirShield, eMasteryExpert},
        {eCreatureLavaSharpshooter, eSpellFireShield, eMasteryBasic},
        {eCreatureSylvanCentaur, eSpellMirth, eMasteryExpert},
        {eCreatureHellSteed, eSpellFireShield, eMasteryBasic}
    };
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.numArmies[1] = 0;
    army& actor = battle.Armies[0][0];
    for (unsigned i = 0; i < sizeof(effects) / sizeof(*effects); ++i) {
        actor.Init(effects[i].unit, 3, NULL, COMBAT_ATTACKER, 0, 94, 0);
        Era::creatureStart(battle);
        const SpellID spell = effects[i].spell;
        const int spells = actor.armyType == eCreatureSacredPhoenix ? 2 : 1;
        bool innate = actor.spellInfluence[spell] == 1000 && actor.spell_level[spell] == effects[i].level &&
                      actor.numSpellInfluences == spells;
        actor.spellInfluence[spell] = 999;
        Era::creatureTurn(actor);
        if (!innate || actor.spellInfluence[spell] != 1000 || actor.numSpellInfluences != spells)
            printf("Wrong innate spell %d on creature %d\n", spell, actor.armyType);
        check(innate && actor.spellInfluence[spell] == 1000 && actor.numSpellInfluences == spells,
              "Restore the innate spell on the next turn without stacking a duplicate");
    }
    bool passive = true;
    for (int id = eCreatureEmissaryOfWar; id <= eCreatureEmissaryOfLore; ++id) {
        actor.Init(TCreatureType(id), 1, NULL, COMBAT_ATTACKER, 0, 94, 0);
        Era::creatureStart(battle);
        passive = passive && actor.retaliationCount == 0;
        actor.ResetRound();
        Era::creatureTurn(actor);
        passive = passive && actor.retaliationCount == 0;
    }
    check(passive, "Emissaries cannot retaliate even after the ordinary round reset");
}

static void checkSantaGuards()
{
    // A Rampart hero brings half as many Dwarves to each free adjacent hex.
    // The enemy at 95 takes one of the six places.
    //
    //       76  77
    //     93  94  95
    //      110 111
    TestBattle match;
    combatManager& battle = *match.battle;
    hero leader;
    leader.initialize(eHeroMephala);
    leader.playerOwner = 0;
    battle.Heroes[0] = &leader;
    army& santa = battle.Armies[0][0];
    santa.Init(eCreatureSantaGremlin, 7, &leader, COMBAT_ATTACKER, 0, 94, 0);
    battle.Armies[1][0].Init(eCreaturePikeman, 5, NULL, COMBAT_DEFENDER, 0, 95, 0);
    Era::santaGuards(battle);
    check(santa.get_dragon_spell() == eSpellIceRay && battle.numArmies[0] == 6 &&
          battle.cell[95].get_army() == &battle.Armies[1][0],
          "Santa readies Ice Bolt and summons guards only on free hexes");
    const int places[] = {93, 110, 76, 111, 77};
    bool placed = true;
    int i;
    for (i = 0; i < 5; ++i) {
        army& guard = battle.Armies[0][1 + i];
        placed = placed && battle.cell[places[i]].get_army() == &guard && guard.armyType == eCreatureDwarf &&
            guard.numTroops == 3 && guard.origPos == -1 && guard.sMonInfo.speed == -1;
    }
    check(placed, "The five Rampart guard stacks each have three Dwarves and cannot move");
    {
        battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
        battle.currArmyIndex = 0;
        battle.giNextAction = COMBAT_ACTION_ARMY_CAST_SPELL;
        battle.giNextActionExtra = -1;
        battle.giNextActionGridIndex = 95;
        Era::Cast cast(NULL, eSpellIceRay);
        check(battle.ModifySpellDamage(70, eSpellIceRay, NULL, NULL, &battle.Armies[1][0], combatManager::ReportDamage) == 70,
              "Without the optional Santa balance Ice Bolt keeps ordinary damage");
    }
    santa.numTroops = 0;
    Era::santaRelease(battle);
    bool released = placed;
    for (i = 1; i < battle.numArmies[0]; ++i) {
        army& guard = battle.Armies[0][i];
        released = released && guard.sMonInfo.speed > 0 && guard.sMonInfo.speed == guard.origSpeed;
    }
    check(released, "The guards regain their speed when their Santa Gremlins die");
    battle.Heroes[0] = NULL;
}

// Triggers.InitializeMonsWithRegeneration and GetStdRenerationAmount.
// The value follows modified creature health even during a battle.
static void checkStackRegeneration()
{
    TestBattle match;
    army& actor = match.battle->Armies[0][0];
    actor.Init(eCreatureHellHydra, 3, NULL, COMBAT_ATTACKER, 0, 94, 0);
    int saved[kNumTownTypes];
    int i;
    for (i = 0; i < kNumTownTypes; ++i) {
        TCreatureType type = gDwellingType[i][TOWN_DWELLING_SLOTS - 1];
        saved[i] = akCreatureTypeTraits[type].hitPoints;
        Era::creatureTable[type].hitPoints = 250;
    }
    actor.sMonInfo.hitPoints = 500;
    actor.residualDamage = 175;
    actor.ResetRound();
    actor.new_turn();
    actor.new_turn();
    check(actor.residualDamage == 75 && actor.numTroops == 3,
          "Hell Hydras regenerate 100 HP exactly once per round");
    actor.sMonInfo.hitPoints = 803;
    check(Era::healing(&actor) == 160, "Regeneration heals a fifth of a creature's HP when that exceeds the minimum");
    Era::creatureTable[gDwellingType[eTownCastle][TOWN_DWELLING_SLOTS - 1]].hitPoints += 2250;
    check(Era::healing(&actor) == 200, "The nine upgraded tier-seven dwellings determine standard healing");

    hero leader;
    leader.initialize(eHeroGier);
    leader.GiveArtifact(type_artifact(eArtifactElixirOfLife), false, false);
    match.battle->Heroes[0] = &leader;
    check(leader.IsWieldingArtifact(eArtifactElixirOfLife) && Era::healing(&actor) == 200,
          "The Elixir and a Hell Hydra's regeneration do not stack");
    actor.Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 94, 0);
    check(Era::healing(&actor) == 200, "The Elixir grants standard healing to a living stack");
    actor.Init(eCreatureSkeleton, 10, NULL, COMBAT_ATTACKER, 0, 94, 0);
    check(!Era::healing(&actor), "The Elixir excludes the undead");
    match.battle->Heroes[0] = NULL;
    for (i = 0; i < kNumTownTypes; ++i)
        Era::creatureTable[gDwellingType[i][TOWN_DWELLING_SLOTS - 1]].hitPoints = saved[i];
}

// Attacks without optional scripts changing the damage or the number of blows.
static void checkAttackFixes()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    battle.bBattleOver = 0;
    battle.combatTerrain = -1;
    battle.gAdjacentIndex[87][COMBAT_DIRECTION_EAST] = 88;
    battle.gAdjacentIndex[88][COMBAT_DIRECTION_WEST] = 87;
    battle.cell[87].refX = 0;
    battle.cell[88].refX = 40;
    battle.cell[97].refX = 400;
    battle.cell[87].refY = battle.cell[88].refY = battle.cell[97].refY = 0;
    army& actor = battle.Armies[0][0];
    army& target = battle.Armies[1][0];

    actor.initialize(eCreatureCavalier, 1, NULL, COMBAT_ATTACKER, 0, 86);
    actor.SetLuck(NULL, NULL, NULL, NULL, NULL, MAGIC_TERRAIN_INVALID);
    target.Init(eCreatureLightCrossbowman, 40, NULL, COMBAT_DEFENDER, 0, 88, 0);
    target.sMonInfo.defenseSkill = actor.sMonInfo.attackSkill;
    check(actor.adjust_damage(&target, 100, false, false, 4, NULL) == 120,
          "A four-hex Cavalier charge adds twenty percent");
    actor.sMonInfo.attributes |= creatureFlyingArmy;
    check(actor.adjust_damage(&target, 100, false, false, 4, NULL) == 100,
          "A flying Cavalier loses the charge bonus");

    // The defender could answer, but Fire Shield takes the last HP first.
    actor.Init(eCreaturePikeman, 1, NULL, COMBAT_ATTACKER, 0, 87, 0);
    actor.residualDamage = actor.sMonInfo.hitPoints - 1;
    actor.sMonInfo.damageLowBound = actor.sMonInfo.damageHighBound = 10;
    target.Init(eCreaturePikeman, 4, NULL, COMBAT_DEFENDER, 0, 88, 0);
    target.sMonInfo.defenseSkill = actor.sMonInfo.attackSkill;
    target.SetSpellInfluence(eSpellFireShield, 3, eMasteryExpert, NULL);
    check(target.can_retaliate(actor), "The Pikemen have a retaliation before the blow");
    actor.do_attack(COMBAT_DIRECTION_EAST);
    check(actor.Is(creatureDead) && target.numTroops == 3 && target.retaliationCount == 1,
          "A Fire Shield kill leaves the defender's retaliation unspent");

    actor.Init(eCreatureNosferatu, 2, NULL, COMBAT_ATTACKER, 0, 87, 0);
    actor.residualDamage = 1;
    target.Init(eCreaturePikeman, 40, NULL, COMBAT_DEFENDER, 0, 88, 0);
    target.sMonInfo.attributes |= creatureClone | creatureSummoned;
    actor.do_attack(COMBAT_DIRECTION_EAST);
    check(target.Is(creatureDead) && actor.residualDamage == 1,
          "Shattering a living creature's clone gives Vampire Lords no health");
    target.Init(eCreaturePikeman, 40, NULL, COMBAT_DEFENDER, 0, 88, 0);
    actor.do_attack(COMBAT_DIRECTION_EAST);
    check(!actor.residualDamage, "The same Vampire Lords heal from living Pikemen");

    const TCreatureType excluded[] = {
        eCreatureGhost, eCreatureCatapult, eCreatureBallista, eCreatureFirstAidTent, eCreatureAmmoCart,
        eCreatureEmissaryOfWar, eCreatureEmissaryOfPeace, eCreatureEmissaryOfMana, eCreatureEmissaryOfLore
    };
    for (size_t i = 0; i < sizeof(excluded)/sizeof(excluded[0]); ++i) {
        actor.Init(eCreatureGhost, 10, NULL, COMBAT_ATTACKER, 0, 87, 0);
        actor.residualDamage = 1;
        actor.sMonInfo.damageLowBound = actor.sMonInfo.damageHighBound = 1000;
        target.Init(excluded[i], 1, NULL, COMBAT_DEFENDER, 0, 88, 0);
        target.sMonInfo.defenseSkill = actor.sMonInfo.attackSkill;
        actor.do_attack(COMBAT_DIRECTION_EAST);
        check(target.Is(creatureDead) && actor.origNumTroops == 10 && actor.numTroops == 10 &&
              actor.residualDamage == 1, "an explicit zero in ZGhost excludes healing and growth");
    }

    // One kill and one Ghost of recoverable HP on either side of the
    // old 32-bit hit * 100 overflow.
    for (int count = 21474; count <= 21475; ++count) {
        actor.Init(eCreatureGhost, count, NULL, COMBAT_ATTACKER, 0, 87, 0);
        actor.sMonInfo.damageLowBound = actor.sMonInfo.damageHighBound = 1000;
        target.Init(eCreaturePikeman, 1, NULL, COMBAT_DEFENDER, 0, 88, 0);
        target.sMonInfo.hitPoints = actor.sMonInfo.hitPoints;
        target.sMonInfo.defenseSkill = actor.sMonInfo.attackSkill;
        actor.do_attack(COMBAT_DIRECTION_EAST);
        check(target.Is(creatureDead) && actor.origNumTroops == count + 1 &&
              actor.numTroops == count + 1 && !actor.residualDamage,
              "overkill heals one Ghost without overflowing or exceeding the victim's HP");
    }

    // Queue Berserk for the impact. The first attack starts clear, the
    // second starts under the spell and must remove it.
    for (int shot = 0; shot < 2; ++shot) {
        const int hex = shot ? 97 : 88;
        if (shot)
            battle.cell[88].armyGroup = battle.cell[88].armyIndex = -1;
        battle.giNextAction = shot ? COMBAT_ACTION_ARMY_SHOOT_ATTACK : COMBAT_ACTION_ARMY_MELEE_ATTACK;
        actor.Init(eCreatureLightCrossbowman, 1, NULL, COMBAT_ATTACKER, 0, 87, 0);
        target.Init(eCreaturePikeman, 40, NULL, COMBAT_DEFENDER, 0, hex, 0);
        target.retaliationCount = 0;
        actor.iPostPowSpellToCast = eSpellBerserk;
        for (int attack = 0; attack < 2; ++attack) {
            const i32 life = target.get_total_hit_points(false);
            if (shot) {
                actor.groupToAttack = target.group;
                actor.indexToAttack = target.index;
                actor.range_attack();
            } else
                actor.do_attack(COMBAT_DIRECTION_EAST);
            check(target.get_total_hit_points(false) < life &&
                  actor.get_spell_time(eSpellBerserk) == (attack ? 0 : 255),
                  shot ? "Berserk acquired during a shot lasts until the next attack"
                       : "Berserk acquired during a melee blow lasts until the next attack");
        }
    }
}

static void checkSpellsWithoutHero()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.iSideSpellPower[0] = 0;
    army& actor = battle.Armies[0][0];
    army& target = battle.Armies[1][0];
    actor.Init(eCreaturePikeman, 3, NULL, COMBAT_ATTACKER, 0, 87, 0);
    actor.residualDamage = 1;
    target.Init(eCreaturePikeman, 1, NULL, COMBAT_DEFENDER, 0, 97, 0);

    // FixNoHero4SpellPower counts the full health of the wounded caster.
    const TSpellTraits& spell = akSpellTraits[eSpellHypnotize];
    for (int air = 0; air < 2; ++air) {
        battle.m_magicTerrain = air ? MAGIC_TERRAIN_MAGIC_CLOUDS : MAGIC_TERRAIN_LUCID_POOLS;
        target.sMonInfo.hitPoints = actor.numTroops * actor.sMonInfo.hitPoints +
            spell.m_mastery_bonus[air ? eMasteryExpert : eMasteryNone];
        const float atLimit = battle.SpellCastWorkChance(eSpellHypnotize, 0, &target, false, true,
                                                         combatManager::eCasterCreature);
        ++target.sMonInfo.hitPoints;
        check(atLimit == 1.0f && !battle.SpellCastWorkChance(eSpellHypnotize, 0, &target, false, true,
                                                            combatManager::eCasterCreature),
              air ? "Hypnotize without a hero gets the Expert bonus on Magic Clouds"
                  : "Hypnotize without a hero gets no mastery bonus from Lucid Pools");
    }

    battle.m_magicTerrain = MAGIC_TERRAIN_INVALID;
    battle.numArmies[0] = 2;
    army& ally = battle.Armies[0][1];
    ally.Init(eCreaturePikeman, 100, NULL, COMBAT_ATTACKER, 1, 88, 1);
    target.Init(eCreaturePikeman, 100, NULL, COMBAT_DEFENDER, 0, 97, 0);
    const i32 life = target.get_total_hit_points(false);
    Era::castAs(actor, eSpellDeathRipple, -1, eMasteryBasic, 2, false);
    check(actor.numTroops == 3 && actor.residualDamage == 1 &&
          ally.get_total_hit_points(false) == life && target.get_total_hit_points(false) < life,
          "A creature's Death Ripple spares itself and its living ally");
}

// The special resistance runs on the second path of SpellCastWorkChance only.
// A Unicorn sends a hostile spell down the other path.
static void checkStackResistance()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    hero caster;
    caster.initialize(eHeroGier);
    caster.playerOwner = 0;
    battle.Heroes[0] = &caster;
    army& target = battle.Armies[1][0];
    target.Init(eCreatureDracolich, 5, NULL, COMBAT_DEFENDER, 0, 97, 0);
    check(get_spell_work_chance(eSpellMagicBolt, target.armyType, &caster, NULL) == 0.8f &&
          battle.SpellCastWorkChance(eSpellMagicBolt, 0, &target, false, true, combatManager::eCasterHero) == 0.8f,
          "The AI and live spell both include the Dracolich's own resistance");
    caster.GiveArtifact(type_artifact(eArtifactOrbOfVulnerability), false, false);
    check(caster.IsWieldingArtifact(eArtifactOrbOfVulnerability) &&
          battle.SpellCastWorkChance(eSpellMagicBolt, 0, &target, false, true, combatManager::eCasterHero) == 0.8f,
          "The Dracolich still resists after the Orb cancels ordinary resistance");
    // A wide Unicorn below the Dracolich shares its aura with the stack above it.
    battle.gAdjacentIndex[114][COMBAT_DIRECTION_NORTHEAST] = 97;
    battle.Armies[1][1].Init(eCreatureUnicorn, 2, NULL, COMBAT_DEFENDER, 1, 114, 1);
    battle.numArmies[1] = 2;
    const float layered=battle.SpellCastWorkChance(eSpellMagicBolt, 0, &target, false, true,
                                                    combatManager::eCasterHero);
    check(target.is_in_aura() && layered>0.6399f && layered<0.6401f,
          "The Unicorn aura applies once after Dracolich resistance even with an Orb");
    check(battle.SpellCastWorkChance(eSpellToughSkin, 1, &target, false, true, combatManager::eCasterHero)==1.0f,
          "A friendly Stone Skin ignores both resistances");
    battle.Heroes[0] = NULL;
}

static void checkTowerTraining()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    const int count = gpGame->townPool.size();
    gpGame->townPool.resize(count + 1);
    town& city = gpGame->townPool[count];
    city.id = count;
    city.playerOwner = 0;
    city.townType = eTownCastle;
    city.set_mask(bitNumber[CASTLE_CASTLE_ID]);
    battle.combatTown = &city;
    battle.numArmies[COMBAT_DEFENDER] = 2;
    army& main = battle.Armies[COMBAT_DEFENDER][0];
    army& side = battle.Armies[COMBAT_DEFENDER][1];
    main.Init(eCreatureArrowTower, 10, NULL, COMBAT_DEFENDER, 0, combatManager::MAIN_BUILDING_GRIDINDEX, -1);
    side.Init(eCreatureArrowTower, 5, NULL, COMBAT_DEFENDER, 1, combatManager::UPPER_TOWER_GRIDINDEX, -1);
    const int month = gpGame->month, week = gpGame->week, day = gpGame->day;
    gpGame->month = gpGame->week = gpGame->day = 1;
    Era::beastDay();
    Era::veteranTowers(battle);
    check(main.numTroops == 10 && side.numTroops == 5, "Towers start without experience on day one");
    gpGame->week = 2;
    Era::beastDay();
    Era::trainBesieged(&city);
    Era::trainBesieged(NULL);
    Era::veteranTowers(battle);
    check(main.numTroops == 20 && side.numTroops == 11 && main.origNumTroops == 10 && side.origNumTroops == 5,
          "Monday and a siege each train five in the keep and three on the flank, a field battle trains neither");
    main.numTroops = 0;
    side.Init(eCreatureArrowTower, 4, NULL, COMBAT_DEFENDER, 1, combatManager::LOWER_TOWER_DRAW_GRIDINDEX, -1);
    Era::veteranTowers(battle);
    check(main.numTroops == 0 && side.numTroops == 10, "The lower tower gains archers without reviving the keep");
    city.playerOwner = 5;
    Era::trainBesieged(&city);
    main.numTroops = 10;
    side.numTroops = 5;
    Era::veteranTowers(battle);
    check(main.numTroops == 10 && side.numTroops == 5, "A new owner loses the old tower bonuses");
    city.set_mask(bitNumber[CASTLE_CITADEL_ID]);
    Era::trainBesieged(&city);
    Era::veteranTowers(battle);
    check(main.numTroops == 10 && side.numTroops == 5, "A Citadel earns no archers");
    city.set_mask(bitNumber[CASTLE_CASTLE_ID]);
    Era::store(Era::TowerTraining, 3 * count, 32765);
    Era::store(Era::TowerTraining, 3 * count + 1, 32766);
    Era::trainBesieged(&city);
    check(Era::read(Era::TowerTraining, 3 * count) == 32770 &&
          Era::read(Era::TowerTraining, 3 * count + 1) == 32769, "Both tower bonuses survive the signed word limit");
    Era::store(Era::TowerTraining, 3 * count, -32766);
    Era::trainBesieged(&city);
    check(Era::read(Era::TowerTraining, 3 * count) == 5, "A wrapped legacy tower starts fresh on its next training");
    for (int i = 0; i < 3; ++i)
        Era::store(Era::TowerTraining, 3 * count + i, 0);
    gpGame->month = month;
    gpGame->week = week;
    gpGame->day = day;
    battle.combatTown = NULL;
    gpGame->townPool.resize(count);
}

// The two ERA patches to DaylySG and weekly growth apply even without GEM.
static void checkSantaDwelling(bool centaurs)
{
    const int count = gpGame->generatorPool.size();
    gpGame->generatorPool.resize(count + 1);
    generator& home = gpGame->generatorPool[count];
    home.genClass = CREATURE_GENERATOR_1;
    home.genType = 95;
    home.Initialize(0);
    check(home.type[0] == eCreatureSantaGremlin && home.population[0] == 1,
          "The Santa Gremlin dwelling starts with one recruit");
    home.population[0] = 9;
    // The ERA jump at 0x760D6D bypasses the dwelling increase, but the
    // second half of DaylySG still visits every computer hero.
    hero& leader = gpGame->heroPool[eHeroSolmyr];
    const hero saved = leader;
    leader.playerOwner = 0;
    leader.heroArmy.armies[0] = eCreatureGrandElf;
    leader.heroArmy.numTroops[0] = 7;
    Era::beastMorning(0);
    check(leader.heroArmy.armies[0] == eCreatureGrandElf, "A person's Grand Elves wait for a choice");
    leader.playerOwner = 5;
    Era::beastMorning(1);
    check(leader.heroArmy.armies[0] == (centaurs ? eCreatureSylvanCentaur : eCreatureGrandElf) &&
          leader.heroArmy.numTroops[0] == 7,
          centaurs ? "At another player's turn the computer's Grand Elves become Sylvan Centaurs without a partner"
                   : "With option 9 off the computer's Grand Elves remain Grand Elves");
    leader = saved;
    check(home.population[0] == 9, "Santa Gremlins do not grow at the start of either player's turn");
    Era::growDwelling(home);
    check(home.population[0] == (Era::engine().gatherCreatures ? 10 : 1),
          "Weekly growth of Santa Gremlins honors the ordinary dwelling accumulation option");
    gpGame->generatorPool.resize(count);
}
