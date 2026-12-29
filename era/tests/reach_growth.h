// Advanced Classes, "advanced classes skills.erm". These effects depend on
// the order of spells, attacks and turns on the actual battle stacks.
namespace SchoolChecks {

// 29587. A computer can open the week without showing the dialog.
static void forecast()
{
    const int local = giThisGamePos;
    const bool solo = gbGoSolo;
    gbGoSolo = false;
    giThisGamePos = 5;
    gpGame->week = 2;
    gpGame->player[0].isHuman = gpGame->player[0].isLocal = false;
    gpGame->player[5].isHuman = gpGame->player[5].isLocal = true;
    Era::store(Era::CurrentMagicWeek, 0, 9);
    Era::newDay();
    Headless::silence();
    int seed;
    for (seed = 0; seed < 1000; ++seed) {
        SRand(seed);
        if (Random(0, 46) == 35)
            break;
    }
    SRand(seed);
    MorningChecks::start(0);
    check(Era::read(Era::CurrentMagicWeek, 0) == 35 && !Headless::heard("Week of Magic"),
          "A computer opening Monday rolls the week without a local dialog");
    MorningChecks::start(5);
    check(Era::read(Era::CurrentMagicWeek, 0) == 35 && !Headless::heard("Week of Magic"),
          "The next player keeps the existing forecast");

    gpGame->week = 3;
    giThisGamePos = 0;
    gpGame->player[0].isHuman = gpGame->player[0].isLocal = true;
    gpGame->player[5].isHuman = gpGame->player[5].isLocal = false;
    Era::newDay();
    // The disabled summoning week (27) becomes the week of mana (44).
    for (seed = 0; seed < 1000; ++seed) {
        SRand(seed);
        if (Random(0, 46) == 27)
            break;
    }
    SRand(seed);
    MorningChecks::start(0);
    check(Era::read(Era::CurrentMagicWeek, 0) == 44 && Headless::heard("bonus spell points when engaging") &&
          Headless::lastPictures.size() == 1 && Headless::lastPictures[0].resource == RES_PRIMARY_SKILL_KNOWLEDGE &&
          !Headless::lastPictures[0].qualifier,
          "The first human on Monday announces ten more spell points in combat instead of summoning");
    gpGame->week = 4;
    Era::newDay();
    Headless::silence();
    for (seed = 0; seed < 1000; ++seed) {
        SRand(seed);
        if (Random(0, 46) == 43)
            break;
    }
    SRand(seed);
    MorningChecks::start(0);
    check(Era::read(Era::CurrentMagicWeek, 0) == 0 && Headless::heard("Nothing special this week") &&
          Headless::lastPictures.size() == 1 && Headless::lastPictures[0].resource == RES_BAD_LUCK &&
          !Headless::lastPictures[0].qualifier,
          "An ordinary week replaces the prior bonus and retains its luck picture");
    giThisGamePos = local;
    gbGoSolo = solo;
}

// 25374. Opening the guild after a hero's book replaces only the plain
// descriptions. Each protection spell names the school it blocks.
static void guild(hero& mage)
{
    Era::bookOpened(mage, false, MAGIC_TERRAIN_INVALID);
    const TSpellTraits& fire = akSpellTraits[eSpellProtectionFromFire];
    check(strstr(fire.m_description[0], "from Fire spells") != NULL,
          "The book of a hero without Fire Magic describes fire protection");
    Era::bookClosed();
    const std::string expert = fire.m_description[3];
    const std::string bolt = akSpellTraits[eSpellTitansLightningBolt].m_description[0];
    Era::plainSpells(true);
    check(strstr(akSpellTraits[eSpellProtectionFromAir].m_description[0], "from Air spells") &&
          strstr(fire.m_description[0], "from Fire spells") && expert == fire.m_description[3] &&
          bolt == akSpellTraits[eSpellTitansLightningBolt].m_description[0],
          "The guild distinguishes Air and Fire protection, leaving Expert and Titan's Lightning Bolt alone");
}

// 38676. The right button on the combat spellbook reports the current side.
static void spellbook(combatManager& battle, const hero& mage)
{
    Headless::silence();
    battle.bSpellsCast[0] = 0;
    check(Era::castSummary(battle) && Headless::heard(mage.name) && Headless::heard("Regular Cast: {Active}"),
          "The caster still has the regular spell this round");
    Headless::silence();
    battle.bSpellsCast[0] = 1;
    check(Era::castSummary(battle) && Headless::heard("Regular Cast: {Disabled}"),
          "The same spellbook shows the spent cast");
    battle.bSpellsCast[0] = 0;
}

// No combat window or sprites. Capture its messages and omit the drawing of
// the nonlethal burn and the tent's refresh. Each group has its own process.
struct UnseenBattle {
    void frame(bool, bool, bool, int, bool, bool) {}
    void mass(bool (&)[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES], int, bool) {}
    void reaction(TSpellEffectID, int) {}
};

static void messageLine(const char* line)
{
    if (*line)
        Headless::said.push_back(line);
}

static void messageCue(army&, const Era::BattleCue& cue)
{
    messageLine(cue.message);
}

// 6623, 6651, 6682. A tent that has a casualty but no wound to select
// opens one hit point. Extra treatment follows at the next stack's turn.
static void treatment(combatManager& b, hero& mage, army& patient, army& tent)
{
    const int cure = COMBAT_ACTION_FIRST_AID_TENT_CURE;
    const int budget = Era::tentBudget(&mage);
    --patient.numTroops;
    Era::battleAction(b, Era::ActivateStack, &tent);
    check(budget > 0 && patient.residualDamage == 1, "The tent can select troops short of a full creature");
    b.currArmyIndex = tent.index;
    Era::battleAction(b, Era::OrderModifiers, &tent, cure, cure, patient.gridIndex, &patient);
    check(Era::tentBudget(&mage) == budget, "Selecting a patient reserves the next treatment");
    patient.residualDamage = 0; // the ordinary tent heals the one-point wound
    b.currArmyIndex = patient.index;
    Headless::silence();
    SRand(77);
    Era::battleAction(b, Era::SelectedStack, &patient);
    const int healed = Era::read(Era::TentHealed, 0);
    const int left = Era::tentBudget(&mage);
    check(healed > 0 && left == budget - healed && patient.numTroops == patient.origNumTroops &&
          patient.sMonInfo.hitPoints - patient.residualDamage == healed &&
          Headless::heard("First Aid tent heals additional"),
          "Extra treatment brings back the lost creature and uses exactly the hit points restored");
    Era::battleAction(b, Era::SelectedStack, &patient);
    check(Era::tentBudget(&mage) == left && Era::read(Era::TentHealed, 0) == healed,
          "The next turn cannot apply the same treatment twice");

    // Repeat the same treatment with a wound equal to the roll. A further
    // casualty leaves room for the zero-HP creature the original created.
    const int previous = patient.residualDamage;
    Era::spendTent(&mage,budget);
    patient.numTroops -= 2;
    patient.residualDamage = healed;
    b.currArmyIndex = tent.index;
    Era::battleAction(b, Era::OrderModifiers, &tent, cure, cure, patient.gridIndex, &patient);
    b.currArmyIndex = patient.index;
    Headless::silence();
    SRand(77);
    Era::battleAction(b, Era::SelectedStack, &patient);
    check(patient.numTroops == patient.origNumTroops-2 && !patient.residualDamage &&
          Headless::heard("resurrects {0} units"),
          "An exact Tent heal closes the wound and reports zero creatures raised");
    patient.numTroops = patient.origNumTroops;
    patient.residualDamage = previous;

    const int remaining = Era::tentBudget(&mage);
    b.currArmyIndex = tent.index;
    Era::battleAction(b, Era::OrderModifiers, &tent, cure, cure, patient.gridIndex, &patient);
    Era::startStack(patient); // A new occupant of the same type and slot.
    b.currArmyIndex = patient.index;
    Era::battleAction(b, Era::SelectedStack, &patient);
    check(remaining>0 && Era::tentBudget(&mage)==remaining && patient.residualDamage==previous,
          "The Tent cannot treat a new occupant of the selected slot");
}

static void enchant(combatManager& b, army& ally, SpellID spell)
{
    b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
    Era::masterOrder(b, &ally, COMBAT_ACTION_CAST_SPELL, ally.gridIndex, spell);
    ally.SetSpellInfluence(spell, 4, eMasteryExpert, b.Heroes[0]);
    Era::masterDone(b, 0);
}

// 27045, 27136. With Power 4 a Master adds (4 * 15 + 200) * 115 / 100 to the fifth.
static void reflectedFire(combatManager& b, army& ally, army& foe)
{
    b.m_magicTerrain = MAGIC_TERRAIN_INVALID;
    check(!b.ValidSpellTargetArmy(eSpellFortune, 0, &foe, true, combatManager::eCasterCreature) &&
          b.SpellCastWorkChance(eSpellFortune, 0, &foe, false, true, combatManager::eCasterCreature, true) > 0 &&
          akSpellTraits[eSpellFortune].m_karma > 0,
          "The hostile Fortune check leaves the ordinary spell friendly");
    check(!Era::flameProof(&foe) && akSpellTraits[eSpellFireShield].m_karma > 0 &&
          !b.ValidSpellTargetArmy(eSpellFireShield, 0, &foe, true, combatManager::eCasterCreature),
          "An enemy can take reflected fire while Fire Shield remains friendly");
    enchant(b, ally, eSpellFireShield);
    b.currControl = b.currArmyGroup = COMBAT_DEFENDER;
    Era::masterOrder(b, &foe, COMBAT_ACTION_ARMY_MELEE_ATTACK, ally.gridIndex, 0);
    Era::aimAt(&ally);
    // Neither a summoned Fire Elemental nor the attacker's resistance
    // interferes with these measurements.
    int seed;
    for (seed = 0; seed < 1000; ++seed) {
        SRand(seed);
        if (Random(0, 99) >= 12 && Random(0, 100) && Random(0, 100) && Random(0, 100))
            break;
    }
    SRand(seed);
    bool blocked = false;
    Era::physicalImpact(Era::PhysicalReaction, foe, ally, 100, false, false, blocked);
    check(Era::shieldBurn(&foe, 20) == 319, "A hero's Fire Shield adds magic damage to the reflected blow");
    ally.SetSpellInfluence(eSpellProtectionFromFire, 4, eMasteryExpert, b.Heroes[0]);
    check(Era::shieldBurn(&foe, 20) == 319,
          "Protection from Fire on the shield bearer leaves the reflected damage intact");
    foe.SetSpellInfluence(eSpellProtectionFromFire, 4, eMasteryExpert, b.Heroes[1]);
    check(Era::shieldBurn(&foe, 20) == 159,
          "Protection from Fire on the attacker halves the reflected damage");
    foe.CancelIndividualSpell(eSpellProtectionFromFire);
    Era::startStack(ally);
    check(Era::shieldBurn(&foe, 20) == 20,
          "Replacing the shield bearer invalidates the attacker's saved blow");
    ally.CancelIndividualSpell(eSpellFireShield);
}

static void attackShield(combatManager& b, army& ally, army& foe)
{
    enchant(b, ally, eSpellShield);
    b.currControl = b.currArmyGroup = COMBAT_DEFENDER;
    Era::masterOrder(b, &foe, COMBAT_ACTION_CAST_SPELL, ally.gridIndex, eSpellMagicBolt);
}

// 21816. The first enemy damage spell consumes Shield's magic ward.
static void ward(combatManager& b, army& ally, army& foe)
{
    attackShield(b, ally, foe);
    Headless::silence();
    check(Era::wardImpact(b, ally, eSpellMagicBolt, 0) == 0 && Headless::said.empty(),
          "A zero damage spell leaves the magic ward intact");
    check(Era::wardImpact(b, ally, eSpellMagicBolt, 200) == 60 && Headless::heard("Shield blocks {140} magic damage"),
          "Master Shield takes Power times ten plus one hundred from the first incoming spell");
    {
        Era::BattleStorage inner;
        check(!Era::protectedFromCast(ally), "A nested encounter inherits neither order nor spell history");
        attackShield(b, ally, foe);
        check(Era::wardImpact(b, ally, eSpellMagicBolt, 200) == 60,
              "A nested encounter has an independent Shield charge");
        inner.retry();
        check(!Era::protectedFromCast(ally), "A replay starts without the preceding spell history");
        attackShield(b, ally, foe);
        check(Era::wardImpact(b, ally, eSpellMagicBolt, 200) == 60,
              "A retry starts with a fresh Shield charge");
    }
    Headless::silence();
    check(Era::protectedFromCast(ally) && Era::wardImpact(b, ally, eSpellMagicBolt, 200) == 200 && Headless::said.empty(),
          "The same Shield cannot block a second damage spell");
    Era::startStack(ally);
    check(Era::wardImpact(b, ally, eSpellMagicBolt, 200) == 60,
          "The next occupant of a slot has its own magic ward");
    Era::masterOrder(b, &foe, COMBAT_ACTION_ARMY_MELEE_ATTACK, ally.gridIndex, 0);
    Era::aimAt(&ally);
    bool blocked = false;
    check(Era::physicalImpact(Era::PhysicalReaction, foe, ally, 200, false, false, blocked) == 60 &&
          Era::physicalImpact(Era::PhysicalReaction, foe, ally, 200, false, false, blocked) == 200,
          "Master Shield retains one physical charge after blocking a spell");
    Era::startStack(ally);
    check(Era::physicalImpact(Era::PhysicalReaction, foe, ally, 140, false, false, blocked) == 0 && blocked,
          "The next occupant can block a blow equal to the exact capacity");
}

// 22595. The seventh possible kind of Crushing Blow reduces all three stats.
static void slayer(combatManager& b, army& ally, army& foe)
{
    enchant(b, ally, eSpellSlayer);
    Era::masterOrder(b, &ally, COMBAT_ACTION_ARMY_MELEE_ATTACK, foe.gridIndex, 0);
    Era::aimAt(&foe);
    const int attack = foe.sMonInfo.attackSkill;
    const int defense = foe.sMonInfo.defenseSkill;
    const int speed = foe.sMonInfo.speed;
    int seed;
    for (seed = 0; seed < 1000; ++seed) {
        SRand(seed);
        if (Random(0, 99) < 22 && Random(0, 6) == 6)
            break;
    }
    SRand(seed);
    Headless::silence();
    Era::afterHit(&ally, &foe, false);
    check(foe.sMonInfo.attackSkill == attack - 5 && foe.sMonInfo.defenseSkill == defense - 5 &&
          foe.sMonInfo.speed == speed - 3 && Headless::heard("by 5/5/3!"),
          "Master Slayer's Crushing Blow reduces an Angel's attack, defense and speed");
    ally.CancelIndividualSpell(eSpellSlayer);
    SRand(seed);
    Era::afterHit(&ally, &foe, false);
    check(foe.sMonInfo.attackSkill == attack - 5, "Dispelling Slayer prevents the same Crushing Blow");
}

// 22770, 22869. The Fireball leaves flames until the start of round two.
static void fireball(combatManager& b, army& ally, army& foe)
{
    b.giNextAction = COMBAT_ACTION_CAST_SPELL;
    b.giNextActionExtra = eSpellSpontaneousCombustion;
    b.giNextActionGridIndex = foe.gridIndex;
    Era::masterOrder(b, &ally, b.giNextAction, foe.gridIndex, b.giNextActionExtra);
    const int dealt = Era::spellImpact(b, foe, eSpellSpontaneousCombustion, 60, 60, true);
    foe.Damage(dealt);
    Era::masterDone(b, 0);
    check(dealt == 60 && foe.get_spell_time(eSpellSpontaneousCombustion) == 1,
          "A Master's Fireball marks the enemy for one more round");
    Headless::silence();
    ++b.turn_number;
    Era::countRound(b);
    ally.ResetRound();
    Era::masterRound(b);
    check(foe.residualDamage == 80 && Headless::heard("Your enemies burn") && Headless::heard("20"),
          "The new round deals and announces another third of the Fireball damage");
    Era::burnStack(foe, 7);
    Era::incinerate(3);
    Headless::silence();
    ++b.turn_number;
    Era::countRound(b);
    ally.ResetRound();
    Era::masterRound(b);
    check(foe.residualDamage == 90 && Headless::heard("Your enemies burn") && Headless::heard("10"),
          "Fire arrows add to the field's Incinerate damage before the report");
}

static void battleMagic()
{
    replaceMember(&combatManager::DrawFrame, &UnseenBattle::frame);
    replaceMember(&combatManager::ShowMassSpell, &UnseenBattle::mass);
    replaceMember(&combatManager::PowEffect, &UnseenBattle::reaction);
    Headless::replace(Era::hitNote, messageLine);
    Headless::replace(Era::showCue, messageCue);
    hero& mage = *gpGame->GetHero(eHeroAdela);
    hero& other = *gpGame->GetHero(eHeroCuthbert);
    other.playerOwner = 5;
    Era::resetCareer(other.id);
    guild(other);
    mage.playerOwner = 0;
    mage.Level = 12;
    mage.numSSs = 0;
    memset(mage.SSLevel, 0, sizeof(mage.SSLevel));
    memset(mage.SSOrder, 0, sizeof(mage.SSOrder));
    Era::resetCareer(mage.id);
    Era::setRank(&mage, eSecSkillFirstAid, eMasteryBasic);
    Era::setRank(&mage, eSecSkillSchoolOfEarthMagic, 4);
    Era::setRank(&mage, eSecSkillSchoolOfFireMagic, 4);
    mage.SetPrimarySkill(ePriSkillPower, 4);

    TestBattle match;
    combatManager& b = *match.battle;
    b.Heroes[0] = &mage;
    b.Heroes[1] = &other;
    b.iPlayer[1] = 5;
    b.currArmyGroup = b.currControl = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    b.mainWindow = NULL;
    b.autoCombatOn = 0;
    b.numArmies[0] = 2;
    army& ally = b.Armies[0][0];
    army& tent = b.Armies[0][1];
    army& foe = b.Armies[1][0];
    ally.Init(eCreatureAngel, 8, &mage, COMBAT_ATTACKER, 0, 87, 0);
    tent.Init(eCreatureFirstAidTent, 1, &mage, COMBAT_ATTACKER, 1, 153, 1);
    foe.Init(eCreatureAngel, 4, &other, COMBAT_DEFENDER, 0, 88, 0);
    Era::beginHits();
    Era::clearMastery();
    Era::clearCare();
    Era::fieldTraining(b);
    Era::deployTraining(b);
    b.turn_number = 1;
    trainFirst(b);
    gConfig.QuickCombat = 0;
    spellbook(b, mage);
    treatment(b, mage, ally, tent);
    reflectedFire(b, ally, foe);
    ward(b, ally, foe);
    slayer(b, ally, foe);
    fireball(b, ally, foe);
    Era::clearTraining();
    Era::clearRounds();
}

} // namespace SchoolChecks
