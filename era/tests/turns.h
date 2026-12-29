// Included by integration.cpp. Combat checks without a window or animation.
#include "era_display.h"
#include "era_battle_bars.h"
#include "era_battle_keys.h"
#include "era_before_battle.h"
#include "era_health_bars.h"
#include "era_marked_spells.h"
#include "era_settings.h"
#include "era_system_options.h"
#include "era_site_battle.h"
#include "era_spell_hints.h"
#include "era_turns.h"
#include "spells.h"

namespace TurnChecks {
static void quickCombat(combatManager& battle)
{
    const Era::Settings saved = Era::settings();
    int quick = gConfig.QuickCombat, spells = gConfig.AutoSpells;
    gpGame->is_tutorial = false;
    battle.IsHuman[0] = 1;
    battle.IsHuman[1] = 0;
    battle.autoCombatOn = false;
    Era::settings().quickCombatType = Era::QuickCombatWithoutSpells;
    gConfig.QuickCombat = 0;
    gConfig.AutoSpells = 1;
    {
        Era::BattlePreparation combat(NULL, 0);
        check(gConfig.QuickCombat && Era::castsNothing(), "quick combat without magic leaves the player's mana alone");
        combat.byHand();
        check(!gConfig.QuickCombat && gConfig.AutoSpells, "a retry is manual and restores the player's spell setting");
    }
    gConfig.AutoSpells = 0;
    Era::settings().quickCombatType = Era::QuickCombatWithSpells;
    {
        Era::BattlePreparation combat(NULL, 0);
        check(gConfig.QuickCombat && gConfig.AutoSpells && !Era::castsNothing(),
              "quick combat with magic overrides the auto-combat spell switch");
    }
    check(!gConfig.QuickCombat && !gConfig.AutoSpells, "the fight does not change the player's preferences");
    gConfig.AutoSpells = 1;
    Era::settings().quickAutoResolve = 0;
    check(!Era::finishAtOnce(battle), "auto combat is visible without instant resolution");
    Era::settings().quickAutoResolve = 1;
    battle.IsHuman[1] = 1;
    check(!Era::finishAtOnce(battle), "a human opponent cannot be skipped");
    battle.IsHuman[1] = 0;
    check(Era::finishAtOnce(battle) && gConfig.QuickCombat && !gConfig.AutoSpells,
          "instant auto-combat finishes without spending mana");
    {
        Era::BattleStorage inner;
        Era::keepBattleSettings();
        check(gConfig.QuickCombat && !gConfig.AutoSpells,
              "A nested fight cannot release instant resolution in the waiting battle");
    }
    Era::keepBattleSettings();
    check(!gConfig.QuickCombat && gConfig.AutoSpells, "the next fight can be played normally");
    {
        Era::BattlePreparation trial(NULL, NO_PLAYER);
        check(Era::finishAtOnce(battle), "The current attempt can resolve instantly");
        trial.retry();
        check(!gConfig.QuickCombat && gConfig.AutoSpells, "Retry discards instant resolution for that attempt");
        check(Era::finishAtOnce(battle), "The next attempt can resolve instantly too");
    }
    check(!gConfig.QuickCombat && gConfig.AutoSpells,
          "Leaving before victory still restores the original spell controls");
    gConfig.QuickCombat = quick;
    gConfig.AutoSpells = spells;
    Era::settings() = saved;
}

static void healthBars()
{
    const Era::Settings previous = Era::settings();
    Era::Settings& options = Era::settings();
    Era::healthBarFocus(true);
    Era::updateHealthKey(false);
    options.healthBar = 1;
    options.barHeld = 0;
    check(!Era::updateHealthKey(true), "permanent strips ignore the shortcut");
    options.barHeld = 1;
    check(Era::updateHealthKey(true) && !Era::updateHealthKey(true) &&
          Era::updateHealthKey(false) && !Era::updateHealthKey(false),
          "press and release each redraw the whole army once, even without animation");
    const bool shown = Era::updateHealthKey(true);
    Era::healthBarFocus(false);
    check(shown && Era::updateHealthKey(true) && !Era::updateHealthKey(true),
          "switching away hides the strips even without a key-up event");
    Era::healthBarFocus(true);
    options.healthBar = 0;
    check(!Era::updateHealthKey(true), "disabled strips cannot be revealed by a held key");
    options = previous;
    Era::HealthStrip above(100, 18, 4), below(100, 18, -4), zero(100, 18, 0);
    check(above.top == 97 && above.height == 3 && below.top == 118 && below.height == 3,
          "the health bar leaves a one-pixel border above or below the troop count");
    check(!zero.height && !Era::HealthStrip(100, 18, -1).height, "no space for a health strip with a shift under two");
    Era::HealthStrip separate(100, 18, -18);
    check(separate.top == 119 && separate.height == 16, "a separate health bar fits inside both borders of its box");
}

struct PanelPointer {
    void point(int, mouseManager::EPointerSet) {}
};

static void markedCost(combatManager& battle, hero& caster)
{
    // InitiateSpell resets the cursor even for a spell without targeting.
    replaceMember(&mouseManager::SetPointer, &PanelPointer::point);
    const hero saved = caster;
    const armyGroup own = *battle.ArmyGroups[0], enemy = *battle.ArmyGroups[1];
    const int quick = gConfig.QuickCombat;
    gConfig.QuickCombat = 1;
    const SpellID spell = eSpellQuicksand;
    caster.SetSpellAccess(spell, true, true);
    Era::markSpell(0, 0, spell);
    std::string rows;
    for (int i = 0; i < GENERAL_TEXT_SPELL_POINTS_INSUFFICIENT_FORMAT; ++i)
        rows += "-\r\n";
    rows += "Cost %d, mana %d\r\n";
    TTextResource text("GENRLTXT.TXT", rows.size(), rows.c_str());
    const TTextResource* savedText = GameText;
    GameText = &text;
    battle.ArmyGroups[0]->Initialize();
    battle.ArmyGroups[1]->Initialize();
    caster.heroArmy.Initialize();
    const int base = caster.GetManaCost(spell, battle.ArmyGroups[1], battle.m_magicTerrain);
    battle.ArmyGroups[1]->Add(eCreaturePegasus, 1);
    const int price = caster.GetManaCost(spell, battle.ArmyGroups[1], battle.m_magicTerrain);
    check(price == base + 2, "Enemy Pegasi raise the spellbook quote by two");
    caster.mana = short(price);
    const Era::SpellQuote displayed = Era::spellQuote(caster,spell,battle.ArmyGroups[1],battle.m_magicTerrain,false);
    caster.SetSpellAccess(spell,false,false);
    const Era::SpellQuote selected = Era::spellQuote(caster,spell,battle.ArmyGroups[1],battle.m_magicTerrain,false);
    check(displayed.cost==price && displayed.available && displayed.affordable &&
          !selected.available && selected.affordable && Era::markedSpell(0,0)==spell,
          "The same book and marked price cannot keep a lost spell available");
    caster.SetSpellAccess(spell,true,true);
    const int balances[] = {-1, 0, base, price-1};
    for (int n = 0; n < 4; ++n) {
        caster.mana = short(balances[n]);
        battle.giNextAction = COMBAT_ACTION_NONE;
        battle.giNextActionGridIndex = 41;
        Headless::silence();
        Era::markedSpellKey(battle, 0, KEYCODE_1);
        char expected[60];
        sprintf(expected, "Cost %d, mana %d", price, balances[n]);
        check(Headless::said.size() == 1 && strstr(Headless::said[0].c_str(), expected) &&
              caster.mana == balances[n] && battle.giNextAction == COMBAT_ACTION_NONE &&
              battle.giNextActionGridIndex == 41 && !battle.bSpellsCast[0] && Era::markedSpell(0,0) == spell,
              "A marked spell checks signed mana against the opponent without consuming a turn");
    }
    caster.mana = short(price);
    Era::markedSpellKey(battle, 0, KEYCODE_1);
    check(battle.giNextAction == COMBAT_ACTION_CAST_SPELL && battle.giNextActionExtra == spell &&
          caster.mana == price, "A marked spell accepts the exact enemy-adjusted quote");
    --caster.mana;
    check(!Era::canPayBattleSpell(battle, 0, spell) && !battle.bSpellsCast[0] && caster.mana == price-1,
          "The final check refuses an order whose balance changed after selection");
    battle.ArmyGroups[1]->Initialize();
    battle.ArmyGroups[0]->Add(eCreaturePegasus, 1);
    caster.heroArmy.Add(eCreatureMage, 1);
    caster.mana = short(caster.GetManaCost(spell, battle.ArmyGroups[1], battle.m_magicTerrain));
    battle.giNextAction = COMBAT_ACTION_NONE;
    Era::markedSpellKey(battle, 0, KEYCODE_1);
    check(caster.mana < base && battle.giNextAction == COMBAT_ACTION_CAST_SPELL,
          "Friendly Pegasi add no surcharge to a Mage's discounted marked spell");
    Era::markSpell(0, 0, eSpellNone);
    battle.giNextAction = COMBAT_ACTION_NONE;
    battle.giNextActionExtra = -1;
    *battle.ArmyGroups[0] = own;
    *battle.ArmyGroups[1] = enemy;
    caster = saved;
    gConfig.QuickCombat = quick;
    GameText = savedText;
    Headless::silence();
}

static void spellPanel(combatManager& battle)
{
    check(Era::spellSlotAt(-56, 23) == 0 && Era::spellSlotAt(-10, 58) == 0 &&
          Era::spellSlotAt(-10, 563) == 9 && Era::spellSlotAt(-10, 598) == 9,
          "the numbers 1 and 0 are on the top and bottom spells");
    check(Era::spellSlotAt(-57, 23) == -1 && Era::spellSlotAt(-9, 23) == -1 &&
          Era::spellSlotAt(-20, 59) == -1 && Era::spellSlotAt(-20, 599) == -1,
          "the gap between spells and the edge of the panel take no clicks");

    hero* caster = gpGame->GetHero(eHeroCuthbert);
    check(Era::casterTitle(caster) == caster->name && !*Era::casterTitle(NULL),
          "summoning and Death Ripple share the caster title even without a hero");
    const unsigned char formation = caster->formation;
    caster->formation = hero::GroupedFormation;
    check(Era::skipTactics(caster), "tight formation alone does not enable Tactics");
    caster->formation |= hero::PlacementFormation;
    check(!Era::skipTactics(caster), "the stronger hero can enable deployment on either side");
    caster->formation = formation;
    caster->clear_spellbook();
    battle.IsHuman[0] = battle.IsLocalHuman[0] = 1;
    battle.IsHuman[1] = battle.IsLocalHuman[1] = 0;
    battle.OnAntiMagicGarrison = false;
    battle.currControl = COMBAT_ATTACKER;
    battle.InPlacementPhase = false;
    battle.DebugNoSpellLimit = false;
    battle.bSpellsCast[0] = 0;
    check(Era::spellPanelSide(battle, 0) < 0, "a side without a hero has no spell panel");
    battle.Heroes[0] = caster;
    check(caster->equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook) &&
          Era::spellPanelSide(battle, 0) == 0 && Era::spellPanelSide(battle, 1) < 0,
          "the local hero with a spellbook gets the panel");
    battle.IsHuman[1] = battle.IsLocalHuman[1] = 1;
    check(Era::spellPanelSide(battle, 0) < 0, "two people on this computer share no panel");
    battle.IsHuman[1] = battle.IsLocalHuman[1] = 0;
    battle.OnAntiMagicGarrison = true;
    check(Era::spellPanelSide(battle, 0) < 0, "an anti-magic garrison prevents the panel");
    battle.OnAntiMagicGarrison = false;

    SpellID choices[kNumCombatSpells];
    caster->SetSpellAccess(eSpellViewEarth, true, true);
    check(Era::spellChoices(*caster, choices) == 0, "no chooser for adventure spells alone");
    caster->SetSpellAccess(eSpellCure, true, true);
    caster->SetSpellAccess(eSpellMagicBolt, false, true);
    check(Era::spellChoices(*caster, choices) == 2 && choices[0] == eSpellMagicBolt &&
          choices[1] == eSpellCure, "temporary and learned spells in spell number order");
    check(Era::markedSpell(0, 0) == eSpellNone, "the panel starts empty");
    markedCost(battle, *caster);
    Era::markSpell(0, 0, eSpellCure);
    Era::markSpell(0, 9, eSpellCure);
    Era::markSpell(7, 9, eSpellMagicBolt);
    check(Era::spellOnKey(battle, 0, KEYCODE_1) == eSpellCure &&
          Era::spellOnKey(battle, 0, KEYCODE_1 + 9) == eSpellCure &&
          Era::spellOnKey(battle, 0, KEYCODE_2) == eSpellNone,
          "one spell can be assigned twice and unassigned keys do nothing");
    battle.InPlacementPhase = true;
    check(Era::spellOnKey(battle, 0, KEYCODE_1) == eSpellNone, "no quick cast in tactics");
    battle.InPlacementPhase = false;
    battle.bSpellsCast[0] = 1;
    check(Era::spellOnKey(battle, 0, KEYCODE_1) == eSpellNone, "one hero spell per turn");
    battle.DebugNoSpellLimit = true;
    check(Era::spellOnKey(battle, 0, KEYCODE_1) == eSpellCure, "unlimited spells cheat works on the panel");
    message remove;
    remove.id=MESSAGE_LEFT_BUTTON_UP;
    remove.qualifier=MESSAGE_MODIFIER_CONTROL;
    check(Era::markedSpellClick(battle,0,0,remove) && Era::markedSpell(0,0)==eSpellNone &&
          Era::markedSpell(0,9)==eSpellCure && Era::markedSpell(7,9)==eSpellMagicBolt,
          "Ctrl-click clears just one marked spell through its panel owner");
    {
        TGzFile save("marked-spells.gz", "wb6");
        check(Era::saveState(&save), "save spell slots");
    }
    Era::clearMapState();
    check(Era::markedSpell(0, 9) == eSpellNone && Era::markedSpell(7, 9) == eSpellNone,
          "changing maps clears all spell slots");
    {
        TGzFile save("marked-spells.gz", "rb");
        check(Era::loadState(&save), "load spell slots");
    }
    check(Era::markedSpell(0, 0) == eSpellNone && Era::markedSpell(0, 9) == eSpellCure &&
          Era::markedSpell(7, 9) == eSpellMagicBolt, "a save keeps each player's choices and cleared slots");

    Era::store(Era::StackXP, 42, 1000);
    Era::keepState(false);
    Era::store(Era::StackXP, 42, 2000);
    Era::markSpell(0, 9, eSpellNone);
    Era::markSpell(0, 0, eSpellMagicBolt);
    Era::keepState(true);
    check(Era::read(Era::StackXP, 42) == 1000 && Era::markedSpell(0, 0) == eSpellMagicBolt &&
          Era::markedSpell(0, 9) == eSpellNone && Era::markedSpell(7, 9) == eSpellMagicBolt,
          "a rematch restores the rules and keeps the players' latest spell choices");
    Era::markSpell(7, 9, eSpellNone);
    Era::keepState(true);
    check(Era::markedSpell(7, 9) == eSpellNone, "cleared slots stay empty on subsequent retries");
}

static army& add(combatManager& battle, int side, int speed, TCreatureType creature = eCreaturePikeman)
{
    int slot = battle.numArmies[side]++;
    army& stack = battle.Armies[side][slot];
    stack.armyType = creature;
    stack.group = ECombatSide(side);
    stack.index = slot;
    stack.numTroops = 5;
    stack.sMonInfo.speed = speed;
    stack.sMonInfo.attributes = creature >= eCreatureCatapult && creature <= eCreatureArrowTower ? creatureSiegeWeapon : 0;
    stack.residualDamage = 0;
    memset(stack.spellInfluence, 0, sizeof(stack.spellInfluence));
    return stack;
}

static void siegeTurns(combatManager& battle)
{
    town city;
    city.townType = eTownCastle;
    battle.combatTown = &city;
    // A tower with no garrisoned archer still has slot zero.
    battle.fortificationLevel = eFortificationNone;
    battle.InitializeArchers();
    battle.fortificationLevel = eFortificationCastle;
    battle.IsSurrounded = battle.InPlacementPhase = false;
    check(combatManager::LoadWallTraitsTable(), "Load the Citadel and Castle tower strengths");
    battle.SetupAndLoadObstacles();
    battle.numArmies[0] = battle.numArmies[1] = 0;
    army& actor = add(battle, 0, 5);
    army& catapult = add(battle, 0, 0, eCreatureCatapult);
    army& defender = add(battle, 1, 4);
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.m_selectorArmy = &actor;
    battle.iDoorStatus = combatManager::DOOR_UP;
    battle.Heroes[0] = gpGame->GetHero(eHeroRion);
    Era::BattleTurn turns[Era::QueueSize];
    check(Era::upcomingTurns(battle, false, turns) == Era::QueueSize &&
          turns[0].stack == &actor && turns[1].stack == &catapult && turns[2].stack == &defender &&
          turns[3].round == 1 && turns[3].stack == &catapult,
          "the catapult comes before ordinary stacks after the current turn");
    battle.DamageWall(eTargetGate, 100);
    check(battle.iDoorStatus == combatManager::DOOR_BROKEN && battle.get_wall_strength(eTargetUpperWall) > 0 &&
          Era::upcomingTurns(battle, false, turns) == Era::QueueSize &&
          turns[1].stack == &catapult && turns[2].stack == &defender,
          "a broken gate still leaves the walls available to the catapult");
    battle.Heroes[0] = NULL;
    if (Era::plugins()) {
        Era::upcomingTurns(battle, false, turns);
        check(turns[1].stack == &defender && turns[2].round == 1, "an unled siege catapult cannot shoot");
    }
    battle.Heroes[0] = gpGame->GetHero(eHeroRion);
    for (int i = eTargetUpperWall; i <= eTargetLowerWall; ++i)
        if (i != eTargetGate)
            battle.DamageWall(TWallTargetId(i), 100);
    battle.fortificationLevel = eFortificationFort;
    Era::upcomingTurns(battle, false, turns);
    check(turns[1].stack == &defender && turns[2].round == 1, "the last wall leaves a Fort with no target");
    battle.fortificationLevel = eFortificationCitadel;
    Era::upcomingTurns(battle, false, turns);
    check(turns[1].stack == &catapult, "a Citadel still has its keep");
    battle.DamageWall(eTargetMainBuilding, 100);
    Era::upcomingTurns(battle, false, turns);
    check(turns[1].stack == &defender, "a Citadel has no side towers to attack");
    battle.fortificationLevel = eFortificationCastle;
    battle.DamageWall(eTargetUpperTower, 100);
    Era::upcomingTurns(battle, false, turns);
    check(turns[1].stack == &catapult, "a Castle's lower tower is still a valid target");
    battle.DamageWall(eTargetLowerTower, 100);
    Era::upcomingTurns(battle, false, turns);
    check(turns[1].stack == &defender && turns[2].round == 1, "the catapult disappears with the last target");
    battle.Heroes[0] = NULL;
    check(!battle.get_wall_strength(eTargetUpperTower) && !battle.get_wall_strength(eTargetLowerTower) &&
          !battle.get_wall_strength(eTargetMainBuilding) && !defender.Is(creatureDead),
          "destroying empty towers leaves the first defending stack alive");
    battle.combatTown = NULL;
    battle.fortificationLevel = eFortificationNone;
}

static void removeObstacle(combatManager& battle)
{
    // A summoned obstacle may have no sprite in quick combat. The origin
    // and both covered hexes must be free even if removal runs twice.
    combatManager::TObstacleInfo shape = {0};
    shape.numSquares = 2;
    shape.sOffsets[1] = 1;
    combatManager::TObstacle obstacle = {0};
    obstacle.info = &shape;
    obstacle.grid_index = 91;
    const int index = battle.Obstacles.size();
    battle.Obstacles.push_back(obstacle);
    battle.cell[91].attributes |= hexcell::IS_OBSTACLE_ORIGIN | hexcell::IS_OBSTACLIZED;
    battle.cell[92].attributes |= hexcell::IS_OBSTACLIZED;
    battle.cell[91].obstacleIndex = battle.cell[92].obstacleIndex = index;
    battle.RemoveObstacle(index);
    battle.RemoveObstacle(index);
    check(!battle.Obstacles[index].sprite && battle.cell[91].obstacleIndex == -1 &&
          battle.cell[92].obstacleIndex == -1 &&
          !(battle.cell[91].attributes & (hexcell::IS_OBSTACLE_ORIGIN | hexcell::IS_OBSTACLIZED)) &&
          !(battle.cell[92].attributes & hexcell::IS_OBSTACLIZED),
          "Remove Obstacle clears a sprite-less obstacle before the null check");
    battle.Obstacles.pop_back();
}

static void raiseTroops(THeroID specialist, SpellID spell, TCreatureType creature)
{
    hero caster;
    caster.initialize(specialist);
    caster.Level = 20;
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.Heroes[0] = &caster;
    battle.iSideSpellPower[0] = 1;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.numArmies[0] = 2;
    battle.numArmies[1] = 0;
    battle.Armies[0][0].Init(eCreatureArchangel, 1, &caster, COMBAT_ATTACKER, 0, 87, 0);
    army& stack = battle.Armies[0][1];
    stack.Init(creature, 200, &caster, COMBAT_ATTACKER, 1, 91, 1);
    stack.numTroops = 2;

    if (spell == eSpellResurrection) {
        char hint[sizeof(gText)] = {0};
        const army& angel = battle.Armies[0][0];
        bool shown = Era::revivalHint(angel, 91, hint);
        char expected[sizeof(gText)];
        sprintf(expected, "Resurrect the %d %s", angel.get_resurrection_size(&stack), stack.GetName());
        check(modFile("Spells Description", "SpDescr.pac") ? shown && !strcmp(hint, expected) : !shown,
              "the Archangel aiming hint comes from the installed spell descriptions");
    }

    i32 before = stack.get_total_hit_points(false);
    battle.CastSpell(spell, 90, combatManager::eCasterCreature, combatManager::INVALID_HEX_INDEX,
                     eMasteryAdvanced, 1);
    check(stack.get_total_hit_points(false) == before, "a cast on an empty hex restores nothing");
    const TSpellTraits& traits = akSpellTraits[spell];
    i32 base = traits.m_power_factor + traits.m_mastery_bonus[eMasteryAdvanced];
    check(caster.GetHeroSpellBonus(spell, stack.sMonInfo.level, base) > 0,
          "the specialist has a positive bonus for the spell preview");
    battle.Resurrect(spell, 91, 1, eMasteryAdvanced, &caster);
    check(stack.get_total_hit_points(false) == before + base,
          "the WoG casting hook discards the bonus for both Resurrection and Animate Dead");
}

static void queueAfterDispel()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.numArmies[0] = battle.numArmies[1] = 0;
    army& fast = add(battle, 0, 20);
    army& slow = add(battle, 1, 6);
    fast.sMonInfo.attackSkill = fast.sMonInfo.defenseSkill = 10;
    fast.origWalkCycleTime = 100;
    fast.numSpellInfluences = 2;
    fast.spellInfluence[eSpellTailWind] = fast.spellInfluence[eSpellPrayer] = 1;
    fast.tailwindBonus = 5;
    fast.prayerBonus = 3;
    Era::BattleTurn turns[Era::QueueSize];
    battle.m_selectorArmy = NULL;
    slow.sMonInfo.speed = 10;
    fast.CancelIndividualSpell(eSpellTailWind);
    check(Era::upcomingTurns(battle, false, turns) == 12 && fast.GetSpeed() == 15 &&
          turns[0].stack == &fast && turns[2].stack == &fast,
          "canceled Haste leaves only Prayer to expire next round");
    slow.sMonInfo.speed = 6;
    fast.CancelIndividualSpell(eSpellPrayer);
    check(Era::upcomingTurns(battle, false, turns) == 12 && fast.GetSpeed() == 12 &&
          turns[0].stack == &fast && turns[1].stack == &slow &&
          turns[2].stack == &fast && turns[3].stack == &slow,
          "dispelling both effects restores speed only once");
    slow.sMonInfo.speed = 14;
    fast.SetSpellInfluence(eSpellTailWind, 1, eMasteryExpert, NULL);
    fast.SetSpellInfluence(eSpellTailWind, 2, eMasteryExpert, NULL);
    check(Era::upcomingTurns(battle, false, turns) == 12 && fast.GetSpeed() > 14 &&
          turns[0].stack == &fast && turns[2].stack == &fast && turns[4].stack == &slow &&
          turns[4].round == 2, "recast Haste stays active through round one and expires at round two");
    fast.CancelIndividualSpell(eSpellTailWind);
    check(fast.GetSpeed() == 12 && slow.GetSpeed() == 14 && turns[5].stack == &fast,
          "the forecast after expiry agrees with the restored speeds");

    fast.spellInfluence[eSpellBlind] = 83;
    slow.spellInfluence[eSpellParalyze] = 84;
    check(Era::upcomingTurns(battle, false, turns) == 1 && turns[0].stack == &fast && turns[0].round == 83,
          "the last round the bar can predict is 83 rounds from now");
}

static void dragonHints()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.m_selectorArmy = NULL;
    const bool descriptions = modFile("Spells Description", "SpDescr.pac");
    army& actor = battle.Armies[0][0];
    army& target = battle.Armies[1][0];
    actor.Init(eCreatureSantaGremlin, 20, NULL, COMBAT_ATTACKER, 0, 87, 0);
    actor.m_faerieDragonSpell = eSpellIceRay;
    target.Init(eCreaturePikeman, 100, NULL, COMBAT_DEFENDER, 0, 97, 0);
    const TSpellTraits& ice = akSpellTraits[eSpellIceRay];
    char hint[sizeof(gText)] = {0}, expected[80];
    const int counts[] = {1, 2, 19, 20};
    SRand(190);
    const int next = SRandom(0, 9999);
    SRand(190);
    bool correct = true;
    for (int n = 0; n < 4; ++n) {
        actor.numTroops = counts[n];
        const int low = (counts[n] - 1) / 2 * ice.m_power_factor + ice.m_mastery_bonus[eMasteryNone];
        const int high = counts[n] / 2 * ice.m_power_factor + ice.m_mastery_bonus[eMasteryNone];
        if (low == high)
            sprintf(expected, "damage: %d,", low);
        else
            sprintf(expected, "damage: %d-%d,", low, high);
        for (int repeat = 0; repeat < 2; ++repeat) {
            const bool shown = Era::creatureSpellHint(battle, target, hint);
            if (descriptions ? !shown || !strstr(hint, expected) : shown)
                correct = false;
        }
    }
    check(correct && SRandom(0, 9999) == next,
          "Santa previews include zero power and both half-point outcomes without rolling on hover");

    hero leader;
    leader.initialize(eHeroSolmyr);
    leader.SetSS(eSecSkillSorcery, eMasteryExpert);
    battle.Heroes[1] = &leader;
    battle.currControl = COMBAT_DEFENDER;
    battle.m_magicTerrain = MAGIC_TERRAIN_MAGIC_PLAINS;
    actor.spellInfluence[eSpellHypnotize] = 2;
    actor.numTroops = 19;
    army& ally = battle.Armies[0][1];
    ally.Init(eCreaturePikeman, 100, NULL, COMBAT_ATTACKER, 1, 71, 1);
    const int base = 9 * ice.m_power_factor + ice.m_mastery_bonus[eMasteryExpert];
    const int boosted = leader.modify_spell_damage(eSpellIceRay, base, &ally);
    sprintf(expected, "damage: %d,", boosted);
    bool shown = Era::creatureSpellHint(battle, ally, hint);
    check(boosted > base && (descriptions ? shown && strstr(hint, expected) : !shown),
          "A hypnotized Santa uses the original stack with the controlling hero and Magic Plains mastery");
    battle.Heroes[1] = NULL;
    battle.currControl = COMBAT_ATTACKER;
    battle.m_magicTerrain = MAGIC_TERRAIN_INVALID;
    actor.Init(eCreatureFaerieDragon, 2, NULL, COMBAT_ATTACKER, 0, 87, 0);
    actor.m_faerieDragonSpell = eSpellIceRay;
    sprintf(expected, "damage: %d,", 10 * ice.m_power_factor + ice.m_mastery_bonus[eMasteryAdvanced]);
    shown = Era::creatureSpellHint(battle, target, hint);
    check(descriptions ? shown && strstr(hint, expected) : !shown,
          "Faerie Dragon previews retain five power per dragon and Advanced mastery");
    strcpy(hint, "standard");
    actor.m_faerieDragonSpell = eSpellTeleport;
    bool teleport = Era::creatureSpellHint(battle, target, hint);
    actor.m_faerieDragonSpell = eSpellRemoveObstacle;
    check(!teleport && !Era::creatureSpellHint(battle, target, hint) && !strcmp(hint, "standard"),
          "Creature Teleport and Remove Obstacle leave their standard target messages intact");
}

static void creatureHints()
{
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.m_selectorArmy = NULL;
    const bool descriptions = modFile("Spells Description", "SpDescr.pac");
    char hint[sizeof(gText)] = {0};
    army& actor = battle.Armies[0][0];
    char expected[sizeof(gText)];
    battle.numArmies[0] = 3;
    actor.Init(eCreaturePitFoe, 1, NULL, COMBAT_ATTACKER, 0, 87, 0);
    army& lower = battle.Armies[0][1];
    army& upper = battle.Armies[0][2];
    lower.Init(eCreaturePikeman, 1, NULL, COMBAT_ATTACKER, 1, 91, 1);
    lower.numTroops = 0;
    lower.ProcessDeath(0);
    upper.Init(eCreatureAngel, 1, NULL, COMBAT_ATTACKER, 2, 91, 2);
    upper.numTroops = 0;
    upper.ProcessDeath(0);
    bool shown = Era::revivalHint(actor, 91, hint);
    sprintf(expected, "Summon 1 Demons from the %s", upper.GetName());
    check(battle.find_demonic_resurrection_target(0, 91) == &upper &&
          actor.get_resurrection_size(&upper) == 1 && actor.get_resurrection_size(&lower) == 0 &&
          (descriptions ? shown && !strcmp(hint, expected) : !shown),
          "A Pit Lord previews the Angel that supplies one Demon above an unusable Pikeman");
}

static void sacrificeOrder()
{
    hero leader;
    leader.initialize(eHeroCuthbert);
    if (!leader.IsWieldingArtifact(eArtifactSpellbook))
        leader.equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook);
    leader.SetSpellAccess(eSpellSacrifice, true, true);
    leader.SetPrimarySkill(ePriSkillPower, 1);
    leader.mana = 100;
    CSprite portrait("caster", RType_combat_hero, 64, 96);
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.cmbtHero[0] = &portrait;
    battle.Heroes[0] = &leader;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.iSideSpellPower[0] = 1;
    battle.OnAntiMagicGarrison = false;
    battle.bSpellsCast[0] = 0;
    battle.numArmies[0] = 3;
    army& pikemen = battle.Armies[0][0];
    army& large = battle.Armies[0][1];
    army& donor = battle.Armies[0][2];
    pikemen.Init(eCreaturePikeman, 10, &leader, COMBAT_ATTACKER, 0, 87, 0);
    large.Init(eCreatureAngel, 4, &leader, COMBAT_ATTACKER, 1, 91, 1);
    donor.Init(eCreaturePikeman, 21, &leader, COMBAT_ATTACKER, 2, 95, 2);
    battle.Armies[1][0].Init(eCreatureGoblin, 10, NULL, COMBAT_DEFENDER, 0, 97, 0);
    pikemen.numTroops = 5;
    large.numTroops = 1;
    large.residualDamage = 6;
    donor.residualDamage = 7;

    const combatManager::TSpellCasterType source = combatManager::eCasterHero;
    const combatManager::SacrificeTargets selected = battle.sacrifice_targets(91, 95, source);
    check(selected.valid() && selected.recipient == &large && selected.donor == &donor &&
          !battle.find_resurrection_target(0, 91, source) &&
          battle.find_resurrection_target(0, 87, source) == &pikemen &&
          !selected.unchanged(battle.sacrifice_targets(87, 95, source)) &&
          !selected.unchanged(battle.sacrifice_targets(91, 87, source)),
          "Sacrifice may raise an Angel too strong for Resurrection and binds both selected identities");

    const int rank = leader.get_spell_level(eSpellSacrifice, battle.m_magicTerrain);
    const int gift = (1 + akSpellTraits[eSpellSacrifice].m_mastery_bonus[rank] +
                      akCreatureTypeTraits[eCreaturePikeman].hitPoints) * donor.numTroops;
    const int hp = large.sMonInfo.hitPoints;
    const int before = large.get_total_hit_points(false);
    const int missing = 4 * hp - before;
    const int restored = (before + gift + hp - 1) / hp - 1;
    const int price = leader.GetManaCost(eSpellSacrifice, battle.ArmyGroups[1], battle.m_magicTerrain);
    char loss[sizeof(gText)], give[sizeof(gText)], hint[sizeof(gText)] = {0};
    sprintf(loss, "Resurrect the %s (lost %d hit points, creatures: 3)", large.GetName(), missing);
    sprintf(give, "To sacrifice the %s (resurrect %d of %d hit points, creatures: %d of 3)",
            donor.GetName(), gift, missing, restored);
    const bool descriptions = modFile("Spells Description", "SpDescr.pac");
    battle.giNextAction = COMBAT_ACTION_CAST_SPELL;
    battle.giNextActionExtra = eSpellSacrifice;
    battle.giNextActionGridIndex = combatManager::INVALID_HEX_INDEX;
    bool correct = true;
    for (int pass = 0; pass < 3; ++pass) {
        if (pass)
            Era::sacrificeHint(battle, 87, true, hint);
        if (pass == 2) {
            battle.giNextActionGridIndex = 87;
            battle.giNextAction = COMBAT_ACTION_NONE;
            if (Era::sacrificeHint(battle, 95, false, hint))
                correct = false;
            battle.giNextAction = COMBAT_ACTION_CAST_SPELL;
            battle.giNextActionGridIndex = combatManager::INVALID_HEX_INDEX;
        }
        bool shown = Era::sacrificeHint(battle, 91, true, hint);
        if (descriptions ? !shown || strcmp(hint, loss) : shown)
            correct = false;
        battle.giNextActionGridIndex = 91;
        shown = Era::sacrificeHint(battle, 95, false, hint);
        if (descriptions ? !shown || strcmp(hint, give) : shown)
            correct = false;
        battle.giNextActionGridIndex = combatManager::INVALID_HEX_INDEX;
        if (Era::sacrificeHint(battle, 95, false, hint))
            correct = false;
    }
    check(correct, "Sacrifice previews use the chosen Angel after a different hover or cancellation");

    battle.giNextActionGridIndex = 91;
    battle.giNextActionGridIndex2 = 95;
    SRand(41);
    const int next = SRandom(0, 9999);
    SRand(41);
    battle.CastSpell(eSpellSacrifice, 91, source, 91, eMasteryNone, 0);
    battle.CastSpell(eSpellSacrifice, 91, source, 93, eMasteryNone, 0);
    battle.CastSpell(eSpellSacrifice, 91, source, 97, eMasteryNone, 0);
    battle.CastSpell(eSpellSacrifice, 93, source, 95, eMasteryNone, 0);
    large.numTroops = large.origNumTroops;
    battle.CastSpell(eSpellSacrifice, 91, source, 95, eMasteryNone, 0);
    large.numTroops = 1;
    check(SRandom(0, 9999) == next && leader.mana == 100 && !battle.bSpellsCast[0] &&
          donor.numTroops == 21 && large.get_total_hit_points(false) == before,
          "Invalid Sacrifice pairs take no mana, donor, turn or resistance roll");
    battle.CastSpell(eSpellSacrifice, 91, source, 95, eMasteryNone, 0);
    check(donor.numTroops == 0 && donor.Is(creatureSacrificed) && large.numTroops == 1 + restored &&
          large.get_total_hit_points(false) == before + gift && pikemen.numTroops == 5 &&
          leader.mana == 100 - price && battle.bSpellsCast[0],
          "A wounded Sacrifice donor gives base health per creature and pays once for the selected recipient");
    battle.cmbtHero[0] = NULL;
}

static void summonBook(bool remagic)
{
    check(Era::spellCaption(eSpellChainLightning).book == Era::BookLineChain &&
          Era::spellCaption(eSpellSummonFireElemental).book ==
              (remagic ? Era::BookLinePlain : Era::BookLineSummon) &&
          Era::spellCaption(eSpellResurrection).aim == Era::AimRevive &&
          Era::spellCaption(eSpellAnimateDead).aim == Era::AimAnimate &&
          Era::spellCaption(eSpellMagicBolt).aim == Era::AimDamage &&
          Era::spellCaption(eSpellFrostRing).aim == Era::AimPlain &&
          Era::spellCaption(kNumSpells).aim == Era::AimStock,
          "The active spell sheet separates summons, living targets, undead targets and untargeted damage");
    hero leader;
    leader.initialize(eHeroSolmyr);
    const bool descriptions = modFile("Spells Description", "SpDescr.pac");
    bool matches = true;
    for (int pass = 0; pass < 2; ++pass) {
        const int power = pass ? 10 : 3;
        leader.SetPrimarySkill(ePriSkillPower, power);
        leader.SetPrimarySkill(ePriSkillKnowledge, pass ? 3 : 10);
        for (int id = eSpellSummonFireElemental; id <= eSpellSummonAirElemental; ++id) {
            const SpellID spell = SpellID(id);
            const TSpecialTerrainType terrain = pass ? MAGIC_TERRAIN_MAGIC_PLAINS : MAGIC_TERRAIN_INVALID;
            const int rank = leader.get_spell_level(spell, terrain);
            const std::string text = TSpellbookWindow::get_spell_description(spell, &leader, false, terrain);
            std::string expected = akSpellTraits[spell].m_description[rank];
            if (descriptions && !remagic) {
                const int count = power * akSpellTraits[spell].m_mastery_bonus[rank];
                char line[80];
                sprintf(line, "\nSummon %d Elementals.", count);
                expected += line;
            }
            if (text != expected) {
                printf("spell %d, mastery %d, power %d: expected '%s', saw '%s'\n",
                       id, rank, power, expected.c_str(), text.c_str());
                matches = false;
            }
        }
    }
    check(matches && Era::reMagic() == remagic,
          remagic ? "ReMagic keeps its Messenger hit point descriptions without an ordinary elemental count" :
                    "All four elemental book counts use battle power and terrain mastery independent of Knowledge");
}

static void turns()
{
    checkBookDamage();
    summonBook(true);
    sacrificeOrder();
    queueAfterDispel();
    dragonHints();
    creatureHints();
    raiseTroops(eHeroAlamar, eSpellResurrection, eCreaturePikeman);
    raiseTroops(eHeroThant, eSpellAnimateDead, eCreatureSkeleton);
    check(!Era::roomForPanels(800, 600) && !Era::roomForPanels(1075, 720) &&
          !Era::roomForPanels(1280, 629) && Era::roomForPanels(1076, 630), "both panels have the ERA size limit");
    check(!Era::queueSelectable(Era::FromMenu, 800, 600) &&
          !Era::queueSelectable(Era::FromMap, 1280, 629) &&
          !Era::queueSelectable(Era::FromBattle, 1280, 720) &&
          Era::queueSelectable(Era::FromMenu, 1076, 630) &&
          Era::queueSelectable(Era::FromMap, 1280, 720),
          "the queue can be changed only outside battle on a screen that fits it");
    check(Era::queueCellAt(809, 0) == 0 && Era::queueCellAt(850, 49) == 0 &&
          Era::queueCellAt(850, 52) == 1 && Era::queueCellAt(809, 621) == 11,
          "all twelve queue cells start beside the field");
    check(Era::queueCellAt(808, 0) == -1 && Era::queueCellAt(851, 0) == -1 &&
          Era::queueCellAt(820, -1) == -1 && Era::queueCellAt(820, 50) == -1 &&
          Era::queueCellAt(820, 622) == -1 && Era::queueCellAt(820, 624) == -1,
          "the border and gaps between cells are inert");

    TestBattle match;
    combatManager& battle = *match.battle;
    battle.numArmies[0] = battle.numArmies[1] = 0;
    army& first = add(battle, 0, 6);
    army& fast = add(battle, 0, 12);
    army& other = add(battle, 0, 6);
    army& right = add(battle, 1, 6);
    army& acting = add(battle, 1, 2);
    battle.currArmyGroup = COMBAT_DEFENDER;
    battle.currArmyIndex = 1;
    battle.m_selectorArmy = &acting;
    Era::BattleTurn turns[Era::QueueSize];
    check(Era::upcomingTurns(battle, false, turns) == 12 && turns[0].stack == &acting &&
          turns[1].stack == &fast && turns[2].stack == &right && turns[3].stack == &first &&
          turns[4].stack == &other && turns[5].round == 1 && turns[10].round == 2,
          "the actor comes first and teams alternate at equal speed in slot order");

    first.sMonInfo.attributes = creatureMorale;
    Era::upcomingTurns(battle, false, turns);
    check(turns[0].stack == &acting && turns[1].stack == &fast,
          "the morale flag alone cannot put another stack before the actor");
    battle.m_selectorArmy = NULL;
    Era::upcomingTurns(battle, false, turns);
    check(turns[0].stack == &fast, "without a selector the previous actor has no priority");
    battle.m_selectorArmy = &acting;
    first.sMonInfo.attributes = creatureWaiting;
    fast.sMonInfo.attributes = creatureWaiting;
    right.sMonInfo.attributes = creatureDone;
    other.spellInfluence[eSpellBlind] = 2;
    Era::upcomingTurns(battle, false, turns);
    check(turns[1].stack == &first && turns[2].stack == &fast && turns[3].round == 1 &&
          turns[4].stack == &right && turns[7].round == 2,
          "waiting reverses the order, a finished stack returns next round, a blinded one later");
    check(first.Is(creatureWaiting) && right.Is(creatureDone) && other.spellInfluence[eSpellBlind] == 2,
          "the forecast does not take a turn");

    first.sMonInfo.attributes = fast.sMonInfo.attributes = right.sMonInfo.attributes = 0;
    fast.spellInfluence[eSpellTailWind] = 1;
    fast.tailwindBonus = 5;
    fast.spellInfluence[eSpellPrayer] = 1;
    fast.prayerBonus = 3;
    right.spellInfluence[eSpellMuckAndMire] = 2;
    right.slowPenalty = 0.5f;
    Era::upcomingTurns(battle, false, turns);
    check(turns[1].stack == &fast && turns[4].stack == &first && turns[5].stack == &fast &&
          turns[6].stack == &right && turns[7].stack == &acting && turns[8].round == 2,
          "haste and prayer end in one round, slow in two");
    Era::upcomingTurns(battle, true, turns);
    check(turns[1].stack == &right && turns[2].stack == &first && turns[3].stack == &fast,
          "the second phase keeps the slowest stack first after waiting flags are cleared");

    first.spellInfluence[eSpellParalyze] = 3;
    fast.spellInfluence[eSpellStoneGaze] = 4;
    acting.spellInfluence[eSpellBlind] = 2;
    right.spellInfluence[eSpellBlind] = 2;
    Era::upcomingTurns(battle, false, turns);
    check(turns[0].round == 2 && turns[0].stack == &other && turns[1].stack == &right,
          "the queue skips empty rounds and brings back stacks when their spells end");

    battle.numArmies[0] = battle.numArmies[1] = 0;
    army& regular = add(battle, 0, 5);
    army& ballista = add(battle, 0, 0, eCreatureBallista);
    army& tent = add(battle, 0, 0, eCreatureFirstAidTent);
    add(battle, 0, 0, eCreatureAmmoCart);
    army& rival = add(battle, 1, 6);
    battle.currArmyIndex = 0;
    battle.m_selectorArmy = &rival;
    Era::upcomingTurns(battle, false, turns);
    check(turns[0].stack == &rival && turns[1].stack == &regular && turns[2].stack == &ballista &&
          turns[3].round == 1, "an ammo cart and a tent with nobody to heal stay out of the bar");
    regular.residualDamage = 1;
    Era::upcomingTurns(battle, false, turns);
    check(turns[3].stack == &tent && turns[4].round == 1, "a wound on its side gives the tent a turn");
    regular.sMonInfo.attributes = creatureDead;
    Era::upcomingTurns(battle, false, turns);
    check(turns[3].round == 1, "a dead stack with residual damage cannot give the tent a turn");
    regular.sMonInfo.attributes = 0;
    battle.InPlacementPhase = true;
    battle.currControl = COMBAT_ATTACKER;
    Era::upcomingTurns(battle, false, turns);
    check(turns[0].stack == &regular && turns[1].stack == &regular && turns[1].round == 1 &&
          turns[11].stack == &regular && turns[11].round == 11,
          "every placement cell is a mobile stack of the placing side");
    siegeTurns(battle);
    removeObstacle(battle);

    char text[16];
    Era::turnCount(9999, text);
    check(!strcmp(text, "9999"), "four digits fit under a creature");
    Era::turnCount(12345, text);
    check(!strcmp(text, "12.3k"), "a five-digit stack is rounded by hundreds");
    Era::turnCount(123456, text);
    check(!strcmp(text, "123.5k"), "a six-digit stack still shows one decimal place");
    Era::turnCount(999949, text);
    check(!strcmp(text, "999.9k"), "the last stack under the million rounding threshold");
    Era::turnCount(999950, text);
    check(!strcmp(text, "1.0M"), "a carry from thousands rounds up to one million");
    Era::turnCount(1000000, text);
    check(!strcmp(text, "1.0M"), "an exact million uses the same suffix");
    Era::turnCount(999949999, text);
    check(!strcmp(text, "999.9M"), "the last stack under the billion rounding threshold");
    Era::turnCount(999950000, text);
    check(!strcmp(text, "1.0B"), "a carry from millions rounds up to one billion");
    Era::turnCount(12345678, text);
    check(!strcmp(text, "12.3M"), "the suffix changes for millions");
    Era::turnCount(2147483647, text);
    check(!strcmp(text, "2.1B"), "the largest possible stack is expressed in billions");
    quickCombat(battle);
    healthBars();
    spellPanel(battle);
}
}
