// The Succubus and computer rewards, and the equipment of a newly born gang leader.
namespace FindRecruits {

static void commanders()
{
    hero* lead = gpGame->GetHero(eHeroFion);
    gpGame->playerDead[5] = false;
    lead->playerOwner = 5;
    lead->experience = 0;
    Era::resetCommander(lead->id);
    Era::Commander officer = {0};
    check(!gpGame->IsLocalHuman(lead->playerOwner) && Era::commanderState(lead, officer) &&
          officer.status == 1 && officer.faction == eTownInferno && !officer.level && !officer.experience,
          "the computer starts with a Succubus taking five percent");

    // FINDINGS 8. The Cyclops Stockpile in ai-visits-era has one upgraded guard.
    armyGroup& own = lead->heroArmy;
    own.Initialize();
    own.Add(eCreatureArchangel, 60, 0);
    own.Add(eCreatureHellHound, 4, 1);
    own.Add(eCreatureHellHound, 3, 2);
    Era::BattlePreparation recruits(lead, NO_PLAYER);
    armyGroup guards;
    guards.Initialize();
    for (int i = 0; i < 5; ++i) {
        guards.armies[i] = i == 2 ? eCreatureCyclopsLord : eCreatureCyclops;
        guards.numTroops[i] = 4;
    }
    recruits.supplies(lead, NULL, &own, &guards);
    check(guards.numTroops[0] == 4 && guards.numTroops[1] == 4 && guards.numTroops[2] == 4 &&
          guards.numTroops[3] == 4 && guards.numTroops[4] == 4 && own.armies[3] == eCreatureNone,
          "sixteen Cyclopes and four Cyclops Kings give no recruits");

    guards.armies[2] = eCreatureCyclops;
    recruits.supplies(lead, NULL, &own, &guards);
    check(guards.numTroops[0] == 3 && guards.numTroops[1] == 4 && guards.numTroops[2] == 4 &&
          guards.numTroops[3] == 4 && guards.numTroops[4] == 4,
          "equal fractional shares choose the earliest slot");
    check(own.armies[3] == eCreatureCyclops && own.numTroops[3] == 1,
          "a new stack keeps the count from the source even in a different slot");
    guards.numTroops[0] = 4;
    own.Add(eCreatureCyclops, 6, 3);
    recruits.supplies(lead, NULL, &own, &guards);
    check(guards.numTroops[0] == 3 && own.armies[3] == eCreatureCyclops && own.numTroops[3] == 8,
          "an existing stack receives the one Cyclops who left the guards");

    const armyGroup saved = own;
    for (int j = 4; j < 7; ++j)
        own.Add(eCreaturePikeman, 1, j);
    guards.Initialize();
    guards.Add(eCreatureLightCrossbowman, 40, 4);
    guards.Add(eCreatureHellHound, 80, 5);
    recruits.supplies(lead, NULL, &own, &guards);
    check(guards.numTroops[4] == 40 && guards.numTroops[5] == 76 && own.numTroops[1] == 8 &&
          own.numTroops[2] == 3, "a full army takes only the species it can merge, exactly once");
    own = saved;
    guards.Initialize();
    guards.Add(eCreatureSwordsman, 30000, 0);
    guards.Add(eCreatureSwordsman, 25000, 1);
    guards.Add(eCreatureSwordsman, 25000, 2);
    recruits.supplies(lead, NULL, &own, &guards);
    check(guards.numTroops[0] == 28500 && guards.numTroops[1] == 23750 && guards.numTroops[2] == 23750 &&
          own.armies[4] == eCreatureSwordsman && own.numTroops[4] == 4000,
          "five percent of eighty thousand troops is distributed without overflowing");
    officer.level = 30;
    Era::saveCommander(lead->id, officer);
    guards.Initialize();
    guards.Add(eCreatureLightCrossbowman, 1, 0);
    guards.Add(eCreatureLightCrossbowman, 9, 6);
    recruits.supplies(lead, NULL, &own, &guards);
    check(guards.numTroops[0] == 1 && guards.numTroops[6] == 7 &&
          own.armies[5] == eCreatureLightCrossbowman && own.numTroops[5] == 2,
          "at twenty percent the larger fraction receives the remaining unit");
    officer.level = 0;
    Era::saveCommander(lead->id, officer);
    hero* spirit = gpGame->GetHero(eHeroCiele);
    const hero oldSpirit = *spirit;
    spirit->initialize(eHeroCiele);
    spirit->playerOwner = 0;
    const bool local = gpGame->player[0].isLocal, human = gpGame->player[0].isHuman;
    gpGame->player[0].isLocal = gpGame->player[0].isHuman = true;
    Era::resetCommander(spirit->id);
    Era::BattlePreparation fight(spirit, lead->playerOwner);
    own.Initialize();
    own.Add(eCreatureSwordsman, 1, 0);
    own.Add(eCreatureSwordsman, 79, 1);
    fight.reserves(spirit, lead, &spirit->heroArmy, &own);
    check(own.numTroops[0] == 1 && own.numTroops[1] == 75,
          "the Spirit takes the entire share from the larger split");
    {
        Era::BattlePreparation nested(lead, spirit->playerOwner);
        nested.reserves(lead, spirit, &own, &spirit->heroArmy);
        Era::welcomeBack(COMBAT_DEFENDER);
        check(own.numTroops[1] == 75,
              "an inner AI encounter cannot take or return the outer Spirit's reserves");
    }
    own.Dismiss(1);
    own.Add(eCreaturePikeman, 8, 1);
    Era::welcomeBack(COMBAT_DEFENDER);
    Era::welcomeBack(COMBAT_DEFENDER);
    check(own.armies[0] == eCreatureSwordsman && own.numTroops[0] == 5 && own.numTroops[1] == 8,
          "returning Swordsmen merge only with Swordsmen and only once");
    own.Initialize();
    own.Add(eCreatureLightCrossbowman, 100, 4);
    fight.reserves(spirit, lead, &spirit->heroArmy, &own);
    own.Dismiss(4);
    Era::welcomeBack(COMBAT_DEFENDER);
    check(own.armies[4] == eCreatureLightCrossbowman && own.numTroops[4] == 5,
          "a wiped stack returns to its original empty slot with its creature type");
    own.numTroops[4] = 100;
    fight.reserves(spirit, lead, &spirit->heroArmy, &own);
    Era::welcomeBack(COMBAT_ATTACKER);
    check(own.numTroops[4] == 95, "the defeated hero cannot regain troops");
    gpGame->player[0].isLocal = local;
    gpGame->player[0].isHuman = human;
    Era::resetCommander(spirit->id);
    *spirit = oldSpirit;
    own = saved;

    // Resolve every award once, including a reward below a level boundary.
    Era::store(Era::KarmicBattles, lead->id, 1);
    {
        Era::MonsterEncounter fight(*lead, eCreaturePikeman, 10);
        {
            Era::BattlePreparation preparation(lead, NO_PLAYER, &fight);
            preparation.encounter(lead, NULL, false, true);
        }
        check(fight.settle(true, false), "The first wandering encounter belongs to the computer hero");
    }
    check(lead->experience == 100 && !Era::read(Era::CommanderDue, lead->id) &&
          Era::commanderState(lead, officer) && officer.experience == 100,
          "a computer win immediately credits the Commander with the same karma award");
    lead->CheckLevel();
    check(Era::commanderState(lead, officer) && officer.experience == 100 &&
          !Era::read(Era::CommanderDue, lead->id),
          "the next level check does not duplicate the Succubus award");
    Era::setFate(lead, Era::GainsExperience, 37, 5);
    Era::fatesMorning(5);
    check(lead->experience == 137 && Era::commanderState(lead, officer) && officer.experience == 137 &&
          !Era::read(Era::CommanderDue, lead->id),
          "a morning blessing credits the computer hero and Commander together");
    lead->CheckLevel();
    check(Era::commanderState(lead, officer) && officer.experience == 137,
          "a later level check pays neither reward twice");
    Era::store(Era::KarmicBattles, lead->id, 28);
    Era::MonsterEncounter next(*lead, eCreaturePikeman, 20);
    {
        Era::BattlePreparation preparation(lead, NO_PLAYER, &next);
        preparation.encounter(lead, NULL, false, true);
    }
    check(next.settle(true, false), "The second encounter retains its own reward");
    check(lead->experience == 1037 && lead->Level == 2 &&
          Era::commanderState(lead, officer) && officer.experience == 1037 && officer.level == 1 &&
          !Era::read(Era::CommanderDue, lead->id),
          "the same victory promotes both hero and Commander when karma crosses a level");
    next.settle(true, false);
    check(lead->experience == 1037 && Era::commanderState(lead, officer) && officer.experience == 1037,
          "settling the battle twice grants no second karma award");
}

// FINDINGS 122. An Aura of Curse shares the spell-specialty type but
// its subject is the curse number, not an adventure spell to teach.
// Keep the leaders at first level and omit artifact gifts to isolate ES_725:288-310.
static void bandits()
{
    const struct Outlaw {
        THeroID id;
        int seed;
        THeroAbilityKind specialty;
        int subject;
        const char* message;
    } gangs[] = {
        {eHeroSandro, 110, eHeroAbilitySpell, 0,
         "the attack curse does not teach Summon Boat"},
        {eHeroThant, 6, eHeroAbilitySpell, 1,
         "the defense curse does not teach Scuttle Boat"},
        {eHeroSeptienna, 2, eHeroAbilitySecondarySkill, eSecSkillMysticism,
         "a Mysticism specialist learns just the legal combat spell"}
    };
    memset(gpGame->m_spellDisabledInfo, 1, sizeof(gpGame->m_spellDisabledInfo));
    gpGame->m_spellDisabledInfo[eSpellMagicBolt] = false;
    gpGame->m_ssDisabled[eSecSkillMysticism] = false;
    Era::BountyResult rule = {0};
    rule.reward = 1500;
    rule.patrol = 10;
    rule.nextDay = 11;
    const int owner = Era::vacantColor();
    for (int i = 0; i < 3; ++i) {
        const Outlaw& gang = gangs[i];
        hero* leader = gpGame->GetHero(gang.id);
        leader->mapX = leader->mapY = leader->mapZ = leader->playerOwner = -1;
        gpGame->heroAllocInfo[gang.id] = -1;
        type_point home(22 + i*4, 25, 0);
        for (int y = 24; y <= 26; ++y)
            for (int x = home.x-1; x <= home.x+1; ++x) {
                NewmapCell* tile = gpGame->worldMap.cell(x, y, 0);
                tile->GroundSet = eTerrainGrass;
                tile->Passable = true;
                tile->IsBlocked = tile->is_trigger = false;
                tile->type = NOTHING;
            }
        // Rebirth adds the number of earlier births to the last seed.
        SRand(gang.seed - Era::read(Era::BirthCount, 0));
        if (!Era::spawnRogue(owner, gang.id, home, 8, rule)) {
            check(false, "place a gang with a known specialty");
            return;
        }
        const THeroSpecificAbility& ability = akHeroSpecificAbilities[gang.id];
        check(ability.m_type == gang.specialty && ability.m_subject == gang.subject,
              "rebirth creates the intended bandit specialty");
        check(leader->IsWieldingArtifact(eArtifactSpellbook) &&
              leader->GetPrimarySkill(ePriSkillKnowledge) == 4 && leader->mana == 40,
              "each gang leader receives a spellbook and forty mana for four Knowledge");
        bool matches = true;
        for (int spell = 0; spell < kNumSpells; ++spell) {
            const bool learned = spell == eSpellMagicBolt;
            if (leader->is_in_spellbook(SpellID(spell)) != learned)
                matches = false;
        }
        check(matches, gang.message);
        // Each book is a separate case on a map with a one-entry board.
        Era::store(Era::BanditHero, 0, 0);
        Era::store(Era::PriceOnHead, gang.id, 0);
    }
}

} // namespace FindRecruits
