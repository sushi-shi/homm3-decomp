// ES 752:63,109. Let the real SpellEffect load ZMGC03.def and advance
// its frames. Only the combat log and final screen drawing are headless.
namespace FindEvasion {

static int messages, frames, watched;
static bool ordered;
static int effect = 86;
static int length = 15;
static std::string spells;

struct Screen {
    void message(const char* line, bool keep, bool)
    {
        ordered = ordered && keep && *line && messages == 0 && frames == 0;
        ++messages;
    }

    void frame(bool update, bool limit, bool clip, int delay, bool refresh, bool wait)
    {
        const combatManager& battle = *gpCombatManager;
        const army& target = battle.Armies[COMBAT_DEFENDER][watched];
        // The last redraw removes the effect. A blocking Wraith has not
        // yet been given its temporary defense pose.
        ordered = ordered && messages == 1 && update && !limit && !clip && delay == 100 &&
                  refresh && wait && battle.gCurLoadedSpellEffect == effect &&
                  !battle.Armies[COMBAT_ATTACKER][0].bShowPowEffect &&
                  !target.Is(creatureDefending) && !!target.bShowPowEffect == (frames < length) &&
                  (frames == length || battle.gCurSpellEffectFrame == frames);
        ++frames;
    }

    void magic(int id, army* stack, int time, bool wince)
    {
        const combatManager& battle = *gpCombatManager;
        check(stack == &battle.Armies[1][0] && time == 100 && !wince && !battle.Heroes[0]->mana,
              "The caster spends all mana before either arrow burst or the critical hit");
        spells += id == 64 ? "64" : id == 82 ? "82" : "?";
    }
};

static void verify(bool visible, const char* label)
{
    check(ordered && messages == int(visible) && frames == (visible ? length + 1 : 0), label);
    ordered = true;
    messages = frames = 0;
}

static void evade(combatManager& battle, bool visible)
{
    army& shooter = battle.Armies[COMBAT_ATTACKER][0];
    army& target = battle.Armies[COMBAT_DEFENDER][0];
    battle.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    bool lands = true;
    check(Era::physicalDamage(&shooter, &target, 20, true, false, lands) == 20,
          "The direct shot still hits the Halflings");
    verify(false, "The direct shot has no evasion animation");
    check(!Era::physicalDamage(&shooter, &target, 20, true, true, lands),
          "The indirect shot misses the Halflings");
    verify(visible, "A visible indirect shot shows one partial block after the message");

    Era::Cast cast(NULL, eSpellMeteorShower);
    battle.giNextAction = COMBAT_ACTION_CAST_SPELL;
    battle.giNextActionGridIndex = target.gridIndex;
    check(battle.ModifySpellDamage(90, eSpellMeteorShower, NULL, NULL, &target, combatManager::SilentDamage) == 90,
          "The center of Meteor Shower still hits the Halflings");
    verify(false, "The center of Meteor Shower has no evasion animation");
    battle.giNextActionGridIndex = target.gridIndex - 1;
    check(!battle.ModifySpellDamage(90, eSpellMeteorShower, NULL, NULL, &target, combatManager::SilentDamage),
          "The edge of Meteor Shower misses the Halflings");
    verify(visible, "A visible Meteor Shower shows the same partial block after the message");
}

static void block(combatManager& battle, bool visible)
{
    gConfig.QuickCombat = !visible;
    army& attacker = battle.Armies[0][0];
    army& target = battle.Armies[1][0];
    target.Init(eCreatureWraith, 6, NULL, COMBAT_DEFENDER, 0, 97, 0);
    effect = 84;
    length = 12;
    SRand(14);
    check(Era::stackDamage(&attacker, &target, 50, false, true) == 50 && !target.Is(creatureDefending),
          "A damage estimate does not roll a Wraith block");
    verify(false, "Estimates show no block");
    check(Era::stackDamage(&attacker, &target, 50, false, false) == 0 &&
          !target.Is(creatureDefending) && target.bShowAttackFrames == visible &&
          (!visible || target.iShowAttackFrameType == cs_defend),
          "the Wraith requests only the block animation");
    verify(visible, "A visible block uses all twelve ZMGC02 frames on the defender");
    battle.numArmies[1] = 2;
    army& second = battle.Armies[1][1];
    second.Init(eCreatureWight, 6, NULL, COMBAT_DEFENDER, 1, 98, 1);
    watched = 1;
    SRand(14);
    check(Era::stackDamage(&attacker, &second, 50, false, false) == 0 &&
          second.bShowAttackFrames == visible && !second.Is(creatureDefending),
          "another stack in the same blow has its own block pose");
    verify(visible, "the second block animates on the Wight");
    watched = 0;
    second.sMonInfo.attributes |= creatureDefending;
    second.DefendBonus = 3;
    Era::afterHit(&attacker, &target, false);
    check(!target.Is(creatureDefending) && second.Is(creatureDefending) && second.DefendBonus == 3,
          "finishing a block neither grants defense nor cancels a real Defend order");
    battle.numArmies[1] = 1;
    battle.cell[98].armyGroup = battle.cell[98].armyIndex = -1;
}

static void arrow(combatManager& battle, bool visible)
{
    gConfig.QuickCombat = !visible;
    hero* caster = gpGame->GetHero(eHeroGem);
    battle.Heroes[0] = caster;
    army& target = battle.Armies[1][0];
    target.Init(eCreaturePikeman, 40, NULL, COMBAT_DEFENDER, 0, 97, 0);
    battle.giNextAction = COMBAT_ACTION_CAST_SPELL;
    battle.giNextActionGridIndex = target.gridIndex;
    caster->mana = 100;
    caster->SSLevel[eSecSkillSorcery] = eMasteryNone;
    spells.erase();
    const Era::CastCharge strong = {200, eSpellEffectMagicBolt_Burst, 2};
    const Era::CastCharge equal = {90, eSpellEffectMagicBolt_Burst, 2};
    Era::store(Era::ManaArrowHit, 0, 777); // An old save during spell resolution.
    {
        Era::Cast resisted(caster, eSpellMagicBolt, &strong);
        check(battle.ModifySpellDamage(90, eSpellMagicBolt, caster, NULL, &target, combatManager::EstimateDamage) == 90 &&
              caster->mana == 100 && spells.empty(), "Estimates cannot consume Mana Arrow");
    }
    check(battle.ModifySpellDamage(90, eSpellMagicBolt, caster, NULL, &target, combatManager::ReportDamage) == 90 &&
          caster->mana == 100 && spells.empty(), "A resisted arrow and an old save leave no pending damage");
    Era::store(Era::ManaArrowHit, 0, 0);
    {
        Era::Cast cast(caster, eSpellMagicBolt, &equal);
        check(battle.ModifySpellDamage(90, eSpellMagicBolt, caster, NULL, &target, combatManager::ReportDamage) == 90 &&
              caster->mana == 100 && spells.empty(),
              "Equal damage clears Mana Arrow without bursts or mana loss");
    }
    // A real hit can also report its increase to the combat log.
    std::string rows;
    for (int i=0; i<GENERAL_TEXT_COMBAT_SPELL_DAMAGE_RAISED_MANY_FORMAT; ++i)
        rows += "-\r\n";
    rows += "%s gain %d damage\r\n";
    TTextResource text("GENRLTXT.TXT", rows.size(), rows.c_str());
    const TTextResource* saved = GameText;
    GameText = &text;
    Era::Cast cast(caster, eSpellMagicBolt, &strong);
    {
        Era::Cast second(NULL, eSpellMagicBolt);
        check(battle.ModifySpellDamage(90, eSpellMagicBolt, caster, NULL, &target, combatManager::ReportDamage) == 90 &&
              caster->mana == 100 && spells.empty(), "Nested arrows leave the hero's own proposal intact");
    }
    caster->SSLevel[eSecSkillSorcery] = eMasteryExpert;
    SRand(14); // zero in one hundred, a critical hit
    check(battle.ModifySpellDamage(90, eSpellMagicBolt, caster, NULL, &target, combatManager::ReportDamage) == 300 &&
          !caster->mana && spells == (visible ? "646482" : ""),
          "A critical Mana Arrow shows both bursts before Poof and applies the multiplier once");
    GameText = saved;
    battle.Heroes[0] = NULL;
}

// ES 789 reads the physical slots. IsWieldingArtifact would also
// count the assembled ring's three components, yielding 80 instead of 50.
static void magi(combatManager& battle)
{
    hero caster;
    caster.initialize(eHeroGier);
    caster.playerOwner = battle.iPlayer[0];
    caster.mana = 0;
    caster.SSLevel[eSecSkillSorcery] = eMasteryNone;
    check(caster.equip_artifact(eArtifactRingOfTheMagi, eArtifactSlotAny),
          "Equip an assembled Ring of the Magi for a spell critical");
    battle.Heroes[0] = &caster;
    army& target = battle.Armies[1][0];
    battle.giNextAction = COMBAT_ACTION_CAST_SPELL;
    battle.giNextActionGridIndex = target.gridIndex;
    Era::Cast cast(&caster, eSpellMeteorShower);
    const int saved = lastSeed();
    for (int roll = 49; roll <= 50; ++roll) {
        int seed = 0;
        do {
            SRand(++seed);
        } while (SRandom(0, 99) != roll && seed < 2048);
        const int next = Random(0, 32767);
        SRand(seed);
        spells.erase();
        for (int hover = 0; hover < 2; ++hover)
            check(battle.ModifySpellDamage(100, eSpellMeteorShower, NULL, NULL, &target,
                                           combatManager::EstimateDamage) == 100 && spells.empty(),
                  "An estimate neither rolls nor presents a critical");
        const int amount = battle.ModifySpellDamage(100, eSpellMeteorShower, NULL, NULL, &target,
                                                    combatManager::SilentDamage);
        check(seed < 2048 && amount == (roll == 49 ? 150 : 100) &&
              spells == (roll == 49 ? "82" : "") && Random(0, 32767) == next,
              "A silent area hit rolls once at the equipped ring's 50 percent threshold");
    }
    SRand(saved);
    battle.Heroes[0] = NULL;
}

} // namespace FindEvasion

static void checkFindEvasion()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    // TestBattle bypasses combatManager::Open. Start its real effect
    // loader with the same empty sprite cache as a newly opened field.
    battle.gCurLoadedSpellIcon = NULL;
    battle.gCurLoadedSpellEffect = eSpellEffectNone;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.Armies[0][0].Init(eCreatureLich, 5, NULL, COMBAT_ATTACKER, 0, 87, 0);
    battle.Armies[1][0].Init(eCreatureHalfling, 50, NULL, COMBAT_DEFENDER, 0, 97, 0);
    FindEvasion::Screen screen;
    replaceMember(&TCombatWindow::combat_message, &FindEvasion::Screen::message);
    replaceMember(&combatManager::DrawFrame, &FindEvasion::Screen::frame);
    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&screen);
    FindEvasion::ordered = true;
    FindEvasion::evade(battle, false);
    if (modFile("WoG", "hmm35wog.pac")) {
        bool loaded = rosterSheet("ZMGC03.def", 15);
        check(loaded, "The installed WoG archive contains the 15 partial block frames");
        if (loaded) {
            gConfig.QuickCombat = 0;
            FindEvasion::evade(battle, true);
        }
        loaded = rosterSheet("ZMGC02.def", 12);
        check(loaded, "The installed WoG archive contains the 12 Wraith block frames");
        if (loaded)
            FindEvasion::block(battle, true);
        battle.LoadSpellEffect(eSpellEffectNone);
    }
    FindEvasion::block(battle, false);
    void (combatManager::*spell)(int, army*, int, bool) = &combatManager::SpellEffect;
    replaceMember(spell, &FindEvasion::Screen::magic);
    FindEvasion::arrow(battle, false);
    FindEvasion::arrow(battle, true);
    FindEvasion::magi(battle);
    battle.mainWindow = NULL;
}

// These effects are sent from OnBeforeBattleAction. Observe their recipients
// and order before either the native spell or the attack has started.
namespace FindCastCues {

static std::string calls;
static army* actor;
static army* zealots;

static void play(const char* name, int maximum, int channel)
{
    check(maximum == -1 && channel == SOUND_CHANNEL_EFFECTS, "A script does not wait for the sound");
    calls += name;
}

struct Screen {
    void message(const char* line, bool keep, bool)
    {
        if (actor->armyType == eCreatureBronzeGorgon)
            check(keep && strstr(line, "Death Stare"), "The stare reports its damage before the effect");
        else
            check(keep && strstr(line, actor->GetName()), "Demonic Rage names the attacker");
        calls += "log";
    }

    void animate(int effect, army* stack, int time, bool wince)
    {
        check(!wince && time == 100, "BM:V uses the ordinary delay and no wince");
        if (effect == 17) {
            check(stack == actor && stack->sMonInfo.attackSkill == 8 && stack->sMonInfo.defenseSkill == 1,
                  "Frenzy precedes the trade of defense for attack");
            calls += "17";
        } else if (effect == 80) {
            const bool lethal = stack->origNumTroops <= 18;
            check(stack == &gpCombatManager->Armies[1][0] && !stack->bSomeUnitsDamaged &&
                  stack->numTroops == (lethal ? 0 : stack->origNumTroops) &&
                  stack->residualDamage == (lethal ? 0 : 1),
                  "The stare shows zero only for the lethal hit, before BM:K");
            calls += "80";
        } else {
            check(stack == zealots && (effect == 75 || effect == 3), "Both effects play on the intercepting stack");
            const int aim = effect == 75 ? gpCombatManager->Armies[1][0].gridIndex : zealots->gridIndex;
            check(gpCombatManager->giNextActionGridIndex == aim, "The ordered hex changes between the two effects");
            calls += effect == 75 ? "75" : "3";
        }
    }

    void redraw(TSpellEffectID effect, int reset)
    {
        const army& stack = gpCombatManager->Armies[1][0];
        check(effect == eSpellEffectNone && !reset && stack.bSomeUnitsDamaged &&
              !!stack.bAllUnitsKilled == (stack.origNumTroops <= 18),
              "SN:D sees the hit and any pending death");
        calls += "draw";
    }
};

static void stare(army& enemy, int count)
{
    actor->armyType = eCreatureBronzeGorgon;
    actor->sMonInfo = akCreatureTypeTraits[actor->armyType];
    actor->numTroops = actor->origNumTroops = 5;
    enemy.Init(eCreaturePikeman, count, NULL, COMBAT_DEFENDER, 0, 88, 0);
    enemy.residualDamage = 1;
    calls.erase();
    Era::store(Era::AlternateAttack, 0, 1);
    check(Era::stackAction(actor, &enemy, false, true, NULL) &&
          calls == "logdeathstr.wav80draw" && enemy.origNumTroops == count &&
          enemy.numTroops == (count > 18 ? count - 18 : 0),
          "Five Mighty Gorgons stare once, then apply eighteen losses or wipe out the stack");
    Era::store(Era::AlternateAttack, 0, 0);
}

static void order(combatManager& battle, int action, int hex, int extra)
{
    battle.giNextAction = action;
    battle.giNextActionGridIndex = hex;
    battle.giNextActionExtra = extra;
    calls.erase();
    Era::actionScripts(battle);
    Era::clearRounds();
}

static void checkOrders(combatManager& battle, army& enemy, bool visible)
{
    gConfig.QuickCombat = !visible;
    battle.giNextActionGridIndex2 = combatManager::INVALID_HEX_INDEX;
    actor->sMonInfo.attackSkill = 8;
    actor->sMonInfo.defenseSkill = 1;
    order(battle, COMBAT_ACTION_ARMY_MELEE_ATTACK, enemy.gridIndex, -1);
    check(calls == (visible ? "logFRENZY.wav17" : "") &&
          actor->sMonInfo.attackSkill == 11 && actor->sMonInfo.defenseSkill == 0,
          "One Frenzy per walk and attack with defense left");
    order(battle, COMBAT_ACTION_ARMY_MELEE_ATTACK, enemy.gridIndex, -1);
    check(calls.empty() && actor->sMonInfo.attackSkill == 11, "Zero defense cannot buy another Frenzy");

    zealots->backlash_chance = 0;
    order(battle, COMBAT_ACTION_CAST_SPELL, enemy.gridIndex, eSpellMeteorShower);
    check(battle.giNextActionGridIndex == zealots->gridIndex && calls == (visible ? "MIRRORIM.wav75" : ""),
          "A Zealot intercepts even the center of an area spell");
    zealots->backlash_chance = 100;
    order(battle, COMBAT_ACTION_ARMY_CAST_SPELL, enemy.gridIndex, eSpellIceRay);
    check(battle.giNextActionGridIndex == actor->gridIndex && calls == (visible ? "MIRRORIM.wav753" : ""),
          "The Zealot reflects a creature spell after interception");
    battle.giNextActionGridIndex2 = 101;
    order(battle, COMBAT_ACTION_CAST_SPELL, enemy.gridIndex, eSpellMagicBolt);
    check(battle.giNextActionGridIndex == actor->gridIndex && battle.giNextActionGridIndex2 == 101 &&
          calls == (visible ? "MIRRORIM.wav753" : ""), "The Zealot keeps ReMagic's second hex intact");
    order(battle, COMBAT_ACTION_CAST_SPELL, actor->gridIndex, eSpellTeleport);
    check(calls.empty() && battle.giNextActionGridIndex == actor->gridIndex && battle.giNextActionGridIndex2 == 101,
          "A friendly Teleport keeps the source and destination");
    order(battle, COMBAT_ACTION_CAST_SPELL, 90, eSpellSacrifice);
    check(calls.empty() && battle.giNextActionGridIndex == 90 && battle.giNextActionGridIndex2 == 101,
          "A Sacrifice over an empty hex cannot be intercepted");
}

// ES 795:1152-1166. The target does not fight back. Run the actual
// AddArmy, PowEffect and ProcessDeath, including the disappearing stack.
struct Rogue {
    bool attack(int hex, bool restore)
    {
        const army& stack = gpCombatManager->Armies[0][1];
        const Era::BattleOrigin* origin = Era::battleOrigin(stack);
        check(origin && origin->temporaryStrike && hex == 88 && !restore &&
              stack.armyType == eCreatureRogue && stack.gridIndex == 89 &&
              stack.origNumTroops == 3 && stack.numTroops == 3 && stack.get_spell_time(eSpellAntiMagic),
              "Three protected assassins strike from the only free adjacent hex");
        calls += "attack";
        return true;
    }
};

static void ambush()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    hero* lead = gpGame->GetHero(THeroID(0));
    battle.Heroes[0] = lead;
    battle.bBattleOver = 0;
    battle.Armies[0][0].Init(eCreatureLightCrossbowman, 3, NULL, COMBAT_ATTACKER, 0, 87, 0);
    battle.Armies[1][0].Init(eCreaturePikeman, 8, NULL, COMBAT_DEFENDER, 0, 88, 0);
    // Only stack zero has room for the attackers. The second stack
    // must not replace it once the first landing hex has been found.
    battle.numArmies[1] = 2;
    battle.Armies[1][1].Init(eCreatureLightCrossbowman, 3, NULL, COMBAT_DEFENDER, 1, 100, 0);
    battle.gAdjacentIndex[88][COMBAT_DIRECTION_EAST] = 89;
    Era::store(Era::AssassinsHired, lead->id, 3);
    replaceMember(&army::attack_hex, &Rogue::attack);
    calls.erase();
    SRand(5); // strike on zero in four, try stack zero first
    Era::battleAction(battle, Era::ReadyStack, &battle.Armies[0][0]);
    const army& stack = battle.Armies[0][1];
    check(calls == "attack" && stack.Is(creatureDead) && stack.Is(creatureSacrificed) &&
          stack.Is(creatureGreyColoring) && !stack.origNumTroops && !stack.numTroops &&
          !stack.bAllUnitsKilled && !stack.get_spell_time(eSpellAntiMagic) &&
          !battle.cell[89].HasArmy() && !battle.cell[89].iBodiesInHex &&
          Era::read(Era::AssassinsHired, lead->id) == 3,
          "The assassins leave no body, active spell or loss and remain available for the next battle");
    SRand(5);
    Era::battleAction(battle, Era::ReadyStack, &battle.Armies[0][0]);
    check(calls == "attack", "A second eligible activation cannot strike twice in one round");
    Era::battleAction(battle, Era::RoundBegins, NULL);
    SRand(5);
    Era::battleAction(battle, Era::ReadyStack, &battle.Armies[0][0]);
    check(calls == "attackattack", "A fresh round lets the same side strike again");
    context.retry();
    SRand(5);
    Era::battleAction(battle, Era::ReadyStack, &battle.Armies[0][0]);
    check(calls == "attackattackattack", "A rematch discards the old side mark");
    Era::store(Era::AssassinsHired, lead->id, 0);
}

} // namespace FindCastCues

static void checkFindCastCues()
{
    FindCastCues::ambush();
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.IsLocalHuman[0] = true;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.bBattleOver = 0;
    battle.numArmies[1] = 2;
    army& actor = battle.Armies[0][0];
    army& enemy = battle.Armies[1][0];
    army& zealots = battle.Armies[1][1];
    actor.Init(eCreatureDualHornedDemon, 4, NULL, COMBAT_ATTACKER, 0, 87, 0);
    enemy.Init(eCreaturePikeman, 8, NULL, COMBAT_DEFENDER, 0, 88, 0);
    zealots.Init(eCreatureZealot, 100, NULL, COMBAT_DEFENDER, 1, 97, 1);
    zealots.armyType = eCreatureWarZealot;
    zealots.spellInfluence[eSpellBacklash] = 3;
    FindCastCues::actor = &actor;
    FindCastCues::zealots = &zealots;
    FindCastCues::Screen screen;
    Headless::replace(launch_sample, FindCastCues::play);
    replaceMember(&TCombatWindow::combat_message, &FindCastCues::Screen::message);
    void (combatManager::*spell)(int, army*, int, bool) = &combatManager::SpellEffect;
    replaceMember(spell, &FindCastCues::Screen::animate);
    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&screen);
    FindCastCues::checkOrders(battle, enemy, false);
    FindCastCues::checkOrders(battle, enemy, true);
    replaceMember(&combatManager::PowEffect, &FindCastCues::Screen::redraw);
    FindCastCues::stare(enemy, 20);
    FindCastCues::stare(enemy, 17);
    battle.mainWindow = NULL;
}

// ES 760:816-868. Both selected slots must be known before side zero
// receives Disease. One side may escape it and still use a target draw.
namespace FindWitcher {

using FindCastCues::calls;

struct Screen {
    void message(const char* line, bool keep, bool)
    {
        check(keep && *line, "Disease is announced before its sound");
        calls += "log";
    }

    void animate(int effect, army* stack, int time, bool wince)
    {
        check(effect == 69 && stack->get_spell_time(eSpellDisease) == 3 && time == 100 && !wince,
              "The victim has three rounds of Disease before its effect");
        calls += stack->group ? "R" : "L";
    }

    void mass(bool (&affected)[combatManager::NUM_SIDES][combatManager::MAX_COMBAT_ARMIES],
              int effect, bool wince)
    {
        const bool human = gpCombatManager->IsHuman[0] != 0;
        bool ordered = !wince && (effect == 19 || effect == 28);
        for (int side = 0; side < 2; ++side)
            for (int slot = 0; slot < combatManager::MAX_COMBAT_ARMIES; ++slot) {
                const bool marked = side == 1 && (effect == 19 ? slot == 0 : human && slot < 2);
                if (affected[side][slot] != marked)
                    ordered = false;
            }
        check(ordered, "Dragonbane marks the dragon, Frenzy marks both neutral stacks only for a human attacker");
        calls += effect == 19 ? "19" : "28";
    }
};

static void round(combatManager& battle, int seed, bool visible, bool both, int left, int right, int next)
{
    battle.Heroes[1] = both ? gpGame->GetHero(THeroID(1)) : NULL;
    gConfig.QuickCombat = !visible;
    calls.erase();
    SRand(seed);
    Era::nextRound(battle);
    check(SRandom(0, 9999) == next &&
          calls == (!visible ? "" : both ? "logDisease.wavLlogDisease.wavR" : "logDisease.wavR"),
          "Both targets are drawn before the curse, with a single visible effect per victim in side order");
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < 2; ++i) {
            army& a = battle.Armies[side][i];
            bool cursed = side ? i == right : both && i == left;
            check(a.get_spell_time(eSpellDisease) == (cursed ? 3 : 0), "Disease uses the selected slot on its side");
            if (a.get_spell_time(eSpellDisease))
                a.CancelIndividualSpell(eSpellDisease);
        }
}

// ES 760:672 uses battle_human_0, independent of the current player,
// the local-machine flag and any human flag on the defending side.
static void opening(combatManager& battle, bool visible, bool human)
{
    battle.IsHuman[0] = human;
    battle.IsHuman[1] = !human;
    battle.IsLocalHuman[0] = false;
    gpGame->player[0].isHuman = human;
    gConfig.QuickCombat = !visible;
    army& dragon = battle.Armies[1][0];
    army& guard = battle.Armies[1][1];
    dragon.Init(eCreatureGreenDragon, 4, NULL, COMBAT_DEFENDER, 0, 88, 0);
    guard.Init(eCreaturePikeman, 8, NULL, COMBAT_DEFENDER, 1, 105, 1);
    const int attack = guard.sMonInfo.attackSkill;
    const int defense = guard.sMonInfo.defenseSkill;
    const int fear = Era::merit(battle.Heroes[0], Era::Dragonbane);
    const int speed = dragon.sMonInfo.speed;
    const type_point pos(8, 8, 0);
    Era::battleMerits(battle, pos);
    calls.erase();
    Era::drawMerits(battle);
    check(calls == (visible ? "WEAKNESS.82M19FRENZY.82M28" : "") && fear > 0 &&
          dragon.sMonInfo.speed == max(1, speed - fear) &&
          guard.sMonInfo.attackSkill == attack + (human ? 2 : 0) &&
          guard.sMonInfo.defenseSkill == defense - (human ? 2 : 0),
          "Only the human attack changes neutral stats, even off-turn, while visible effects run in both cases");
}

} // namespace FindWitcher

static void checkFindWitcher()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.Heroes[0] = gpGame->GetHero(THeroID(0));
    battle.numArmies[0] = battle.numArmies[1] = 2;
    for (int i = 0; i < 2; ++i) {
        battle.Armies[0][i].Init(eCreatureLightCrossbowman, 3, NULL, COMBAT_ATTACKER, i, 87 + 17*i, i);
        battle.Armies[1][i].Init(eCreaturePikeman, 8, NULL, COMBAT_DEFENDER, i, 88 + 17*i, i);
    }
    FindWitcher::Screen screen;
    Headless::replace(launch_sample, FindCastCues::play);
    replaceMember(&TCombatWindow::combat_message, &FindWitcher::Screen::message);
    void (combatManager::*spell)(int, army*, int, bool) = &combatManager::SpellEffect;
    replaceMember(spell, &FindWitcher::Screen::animate);
    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&screen);
    SRand(1);
    SRandom(0, 99);
    SRandom(0, 99);
    int unranked = SRandom(0, 9999);
    SRand(1);
    Era::nextRound(battle);
    check(SRandom(0, 9999) == unranked, "No target rolls when both chances fail");

    // Give each participating hero their own rank, including hero zero.
    battle.Heroes[0]->id = THeroID(0);
    battle.Heroes[0]->playerOwner = 0;
    hero* defender = gpGame->GetHero(THeroID(1));
    defender->id = THeroID(1);
    defender->playerOwner = 1;
    Era::store(Era::Achievements, Era::Witcher, 9);
    Era::store(Era::Achievements, 16 + Era::Witcher, 9);
    int seed;
    for (seed = 0; seed < 1000; ++seed) {
        SRand(seed);
        if (SRandom(0, 99) >= 90 || SRandom(0, 99) >= 90)
            continue;
        int left = SRandom(0, 1);
        int right = SRandom(0, 1);
        if (left == right)
            continue;
        int next = SRandom(0, 9999);
        FindWitcher::round(battle, seed, false, false, left, right, next);
        FindWitcher::round(battle, seed, true, false, left, right, next);
        // Hot seat. Check both players before either makes an order. The
        // spells still land in a quick battle but no log or sound should run.
        battle.iPlayer[1] = 1;
        battle.IsHuman[0] = battle.IsHuman[1] = 1;
        battle.IsLocalHuman[0] = battle.IsLocalHuman[1] = 1;
        FindWitcher::round(battle, seed, false, true, left, right, next);
        FindWitcher::round(battle, seed, true, true, left, right, next);
        battle.IsLocalHuman[0] = battle.IsLocalHuman[1] = 0;
        battle.iPlayer[1] = -1;
        break;
    }
    check(seed < 1000, "A Witcher roll can select two different slots");
    Era::store(Era::Achievements, Era::Witcher, 0);
    Era::store(Era::Achievements, 16 + Era::Witcher, 0);
    defender->playerOwner = -1;

    loadEmptySurface();
    NewmapCell* tile = gpGame->get_cell(type_point(8, 8, 0));
    tile->type = MONSTER;
    tile->objectIndex = eCreatureGreenDragon;
    replaceMember(&combatManager::ShowMassSpell, &FindWitcher::Screen::mass);
    battle.Heroes[1] = NULL;
    const int player = giCurPlayer;
    const bool human = gpGame->player[0].isHuman;
    giCurPlayer = 1;
    battle.Heroes[0]->playerOwner = 0;
    Era::store(Era::Achievements, Era::Dragonbane, 1);
    Era::store(Era::Achievements, Era::Punisher, 20000);
    FindWitcher::opening(battle, false, false);
    FindWitcher::opening(battle, false, true);
    FindWitcher::opening(battle, true, false);
    FindWitcher::opening(battle, true, true);
    Era::store(Era::Achievements, Era::Dragonbane, 0);
    Era::store(Era::Achievements, Era::Punisher, 0);
    battle.Heroes[0]->playerOwner = -1;
    gpGame->player[0].isHuman = human;
    giCurPlayer = player;
    battle.mainWindow = NULL;
}
