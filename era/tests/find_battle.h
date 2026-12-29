namespace FindBattle {

static int casts;

struct CaveSpells {
    void cast(SpellID spell, int hex, combatManager::TSpellCasterType source, int second,
              TSkillMastery rank, i32 power)
    {
        static const int aim[] = {25, 93, 161, 1};
        const bool arrow = casts == 3;
        check(casts < 4 && hex == aim[casts] &&
              source == combatManager::eCasterCreature && second == -1 &&
              gpCombatManager->get_current_army()->armyType == eCreatureArchMage &&
              spell == (arrow ? eSpellMagicBolt : eSpellRemoveObstacle) &&
              rank == (arrow ? eMasteryBasic : eMasteryExpert) && power == (arrow ? 1 : 3),
              "The Archmages remove three obstacles from top to bottom before firing Magic Arrow");
        ++casts;
    }
};

// Adventure Cave 1913-1919. Play the Golem's spells in quick combat, then
// observe the calls to the spell renderer for the Archmage on the same board.
static void gates(hero& own, Era::Visit& visit, Era::VisitResult& choice)
{
    TestBattle context;
    combatManager& battle = *context.battle;
    choice.severity = 7;
    choice.enemy = eCreatureGoldGolem;
    armyGroup guards;
    Era::LandmarkBattle scene(own, visit, choice, guards);
    Era::BattlePreparation prepared(NULL, NO_PLAYER);
    check(Era::cavernFight(), "the cave owns its battlefield");
    {
        Era::BattlePreparation inner(NULL, NO_PLAYER);
        check(!Era::cavernFight(), "an inner battle has no cave walls or fog");
    }
    check(Era::cavernFight(), "the outer arena is available after the inner battle");
    battle.SetupAndLoadObstacles();
    const int hex[] = {25, 93, 161};
    int obstacle[3];
    int i;
    for (i = 0; i < 3; ++i) {
        obstacle[i] = battle.cell[hex[i]].obstacleIndex;
        if (unsigned(obstacle[i]) >= battle.Obstacles.size()) {
            check(false, "The three cave gates start closed");
            return;
        }
    }
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.Armies[0][0].Init(eCreatureCrusader, 12, NULL, COMBAT_ATTACKER, 0, 1, 0);
    army& golem = battle.Armies[1][0];
    golem.Init(eCreatureGoldGolem, 10, NULL, COMBAT_DEFENDER, 0, 94, 0);
    Era::clearRounds();
    battle.turn_number = 0;
    Era::countRound(battle);
    Era::battleAction(battle, Era::EnvironmentRound, NULL);
    check(battle.cell[25].obstacleIndex >= 0, "The Golems wait through the opening round");
    ++battle.turn_number;
    Era::countRound(battle);
    golem.bShowAttackFrames = true;
    Era::battleAction(battle, Era::EnvironmentRound, NULL);
    check(!golem.bShowAttackFrames && battle.cell[25].obstacleIndex < 0 &&
          battle.cell[93].obstacleIndex < 0 && battle.cell[161].obstacleIndex < 0 &&
          battle.cell[29].obstacleIndex >= 0 && battle.currArmyGroup == COMBAT_ATTACKER,
          "Gold Golems cast in quick combat and leave the other gates and current turn alone");
    replaceMember(&combatManager::CastSpell, &CaveSpells::cast);
    battle.Armies[1][1].Init(eCreatureArchMage, 90, NULL, COMBAT_DEFENDER, 1, 99, 0);
    gConfig.QuickCombat = 0;
    Era::battleAction(battle, Era::EnvironmentRound, NULL);
    check(!casts, "An empty hex needs no Remove Obstacle effect");
    for (i = 0; i < 3; ++i)
        battle.PlaceObstacle(battle.Obstacles[obstacle[i]], obstacle[i], hex[i], hexcell::IS_BLOCKED);
    battle.numArmies[1] = 2;
    Era::battleAction(battle, Era::EnvironmentRound, NULL);
    check(casts == 4, "The Archmages cast once per occupied gate and once per living enemy");
    gConfig.QuickCombat = 1;
    Era::clearRounds();
}

// Adventure Cave 655. BA:B12 replaces the image seen by SetupCombat.
// Castle troops still get their grass bonus and Dungeon troops do not.
static void cavern()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    gpAdvManager->map = &gpGame->worldMap;
    const type_point place(5, 6, 0);
    NewmapCell& cell = *gpGame->get_cell(place);
    const NewmapCell before = cell;
    cell.GroundSet = eTerrainGrass;
    cell.IsBeachBorder = false;
    cell.type = PYRAMID;
    cell.objectIndex = 57;
    cell.is_trigger = true;
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner = 0;
    own.heroArmy.Initialize();
    own.heroArmy.Add(eCreatureCrusader, 12, 0);
    Era::Visit visit = {0};
    visit.site = 57;
    visit.x = place.x;
    visit.y = place.y;
    visit.hero = own.id;
    Era::VisitResult choice = {0};
    choice.enemy = eCreatureMinotaurKing;
    choice.quantity = 70;
    choice.severity = 3;
    armyGroup guards;
    {
        Era::LandmarkBattle scene(own, visit, choice, guards);
        battle.SetupCombat(place, &own, &own.heroArmy, -1, NULL, NULL, &guards, place.x, place.y, 123, false);
        check(battle.cBkgName && !strcmp(battle.cBkgName, "CmBkSub.pcx") &&
              battle.combatTerrain == eTerrainSubterranean && cell.GroundSet == eTerrainGrass,
              "The cave battle uses subterranean ground while the entrance stays on grass");
        const Era::OpeningFormation formation(battle, false);
        check(formation.hex[0] == 96 && formation.hex[7] == 140,
              "The cave uses both armies' first slots");
        // Omit hero bonuses here to isolate the three terrain adjustments.
        for (int side = 0; side < 2; ++side) {
            army& a = battle.Armies[side][0];
            const TCreatureType kind = side ? eCreatureMinotaurKing : eCreatureCrusader;
            a.Init(kind, 10, NULL, ECombatSide(side), 0, formation.hex[side * 7], 0);
            const TCreatureTypeTraits& base = akCreatureTypeTraits[kind];
            const int bonus = side;
            check(a.OnNativeTerrain == (side == COMBAT_DEFENDER) && a.sMonInfo.speed == base.speed + bonus &&
                  a.sMonInfo.attackSkill == base.attackSkill + bonus && a.sMonInfo.defenseSkill == base.defenseSkill + bonus,
                  side ? "Minotaurs receive their native Dungeon bonus" : "Crusaders lose their grass bonus underground");
        }
    }
    battle.SetupCombat(place, &own, &own.heroArmy, -1, NULL, NULL, &guards, place.x, place.y, 123, false);
    check(battle.cBkgName && !strncmp(battle.cBkgName, "CmBkGr", 6) && battle.combatTerrain == eTerrainGrass,
          "The next battle on the same square has the grass picture again");
    gates(own, visit, choice);
    cell = before;
}

// Enhanced Monsters 854. Let CastSpell apply the spell and report its
// effects, intercepting only the drawing, sounds and combat log.
namespace Instinct {

static std::string sequence;
static int expected;
static army* first;
static army* second;

struct View {
    void selector() {}
    void line(const char* text, bool, bool)
    {
        if (sequence == "S")
            check(text && strstr(text, first->GetName()) &&
                  (expected != eSpellEffectSorrow || strstr(text, second->GetName())),
                  "The Sorrow message names both the attacker and the Bone Dragons striking back");
        sequence += 'L';
    }
    void picture(int effect, army* stack, int delay, bool wince)
    {
        if (gpCombatManager->IsQuickCombat())
            return;
        check(effect == expected && stack == first && delay == 100 && !wince,
              "The power's picture is shown once at the affected stack");
        sequence += 'V';
    }
};

static int minimum(int low, int) { return low; }
static void sound(const char*, int, int) { sequence += 'S'; }

static void answer(TCreatureType enemy, bool immune, bool fought=true)
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.numArmies[0] = 2;
    army& next = battle.Armies[0][0];
    army& archer = battle.Armies[0][1];
    army& target = battle.Armies[1][0];
    const bool mummy = enemy == eCreatureMummy;
    next.Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 35, 0);
    archer.Init(eCreatureLightCrossbowman, 30, NULL, COMBAT_ATTACKER, 1, 86, 1);
    // The defending Bone Dragons face left and occupy 88 and 87.
    // The Mummies must be far enough away for a shot.
    target.Init(enemy, 8, NULL, COMBAT_DEFENDER, 0, mummy ? 100 : 88, 0);
    if (immune)
        archer.sMonInfo.attributes |= creatureImmuneToFireSpells;
    battle.giNextAction = mummy ? COMBAT_ACTION_ARMY_SHOOT_ATTACK : COMBAT_ACTION_ARMY_MELEE_ATTACK;
    battle.giNextActionGridIndex = mummy ? target.gridIndex : 87;
    check(battle.cell[archer.gridIndex].get_army() == &archer &&
          battle.cell[battle.giNextActionGridIndex].get_army() == &target,
          "The Archer and the target of its attack occupy separate hexes");
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 1;
    Era::beginInstinct(battle);
    Era::instinctStart(battle);
    if (!mummy && fought) {
        Era::Answer reply(target);
        Era::instinctHarm(&target,&archer,10);
    }
    Era::instinctEnd();
    battle.currArmyIndex = 0;
    first = &archer;
    second = &target;
    expected = mummy ? eSpellEffectCurse : eSpellEffectSorrow;
    View view;
    battle.mainWindow = reinterpret_cast<TCombatWindow*>(&view);
    battle.highlighterOn = false;
    battle.m_selectorArmy = NULL;
    gConfig.QuickCombat = 0;
    sequence.erase();
    Era::instinctOver(battle);
    gConfig.QuickCombat = 1;
    battle.mainWindow = NULL;
    const i32 turns = archer.get_spell_time(mummy ? eSpellCurse : eSpellSorrow);
    if (!fought) {
        check(sequence.empty() && !turns, "Having a retaliation available cannot trigger Sorrow without striking back");
        return;
    }
    const bool correct = sequence == (mummy ? "LV" : "SLVL") && turns == (immune ? 0 : 3);
    if (!correct)
        printf("find_instinct %s: sound (S), log (L), picture (V) order '%s', duration %d\n",
               target.GetName(), sequence.c_str(), turns);
    check(correct,
          immune ? "The Mummy still announces Curse and plays its picture against an immune archer" :
          mummy ? "The Mummy applies Curse directly with one announcement and picture" :
                  "The Bone Dragon casts Sorrow with one picture over the attacking archer");
}

static void venom(bool attackerNext)
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    army& actor = battle.Armies[0][0];
    army& wyvern = battle.Armies[1][0];
    actor.Init(eCreaturePikeman,90,NULL,COMBAT_ATTACKER,0,86,0);
    wyvern.Init(eCreatureWyvern,3,NULL,COMBAT_DEFENDER,0,88,0);
    actor.retaliationCount = 2;
    wyvern.retaliationCount = 4;
    battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    battle.giNextActionGridIndex = 87;
    Era::beginInstinct(battle);
    Era::instinctStart(battle);
    {
        Era::Answer reply(wyvern);
        Era::instinctHarm(&wyvern,&actor,10);
        --wyvern.retaliationCount;
    }
    Era::instinctEnd();
    if (!attackerNext)
        battle.currControl = battle.currArmyGroup = COMBAT_DEFENDER;
    Era::instinctOver(battle);
    check(actor.retaliationCount==2 && wyvern.retaliationCount==3 && actor.numTroops<90,
          "Wyvern venom damages the attacker without swapping or refunding counters");
    battle.giNextAction = COMBAT_ACTION_ARMY_MOVE;
    Era::instinctStart(battle);
    check(battle.giNextAction==(attackerNext ? COMBAT_ACTION_ARMY_WAIT : COMBAT_ACTION_ARMY_MOVE),
          "Only the victim of Wyvern venom can wait and only when it acts next");
    Era::instinctEnd();
}

static int fireballs;
static int shotPower;
struct Fireball {
    void cast(SpellID spell,int hex,combatManager::TSpellCasterType source,int,
              TSkillMastery rank,i32 power)
    {
        combatManager& battle = *gpCombatManager;
        const int effective = battle.m_magicTerrain==MAGIC_TERRAIN_MAGIC_PLAINS ? eMasteryExpert : rank;
        check(spell==eSpellSpontaneousCombustion && source==combatManager::eCasterCreature &&
              hex==100 && power==shotPower &&
              battle.ComputeSpellDamage(spell,power,effective,NULL,NULL,NULL,combatManager::EstimateDamage)==10*shotPower,
              "Lava Sharpshooters keep ten damage per power on ordinary terrain and Magic Plains");
        ++fireballs;
    }
};

static void lava()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    army& actor = battle.Armies[0][0];
    army& victim = battle.Armies[1][0];
    actor.Init(eCreatureLavaSharpshooter,8,NULL,COMBAT_ATTACKER,0,86,0);
    victim.Init(eCreaturePikeman,90,NULL,COMBAT_DEFENDER,0,100,0);
    battle.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    battle.giNextActionGridIndex = victim.gridIndex;
    Era::beginInstinct(battle);
    replaceMember(&combatManager::CastSpell, &Fireball::cast);
    const SpellID spell = eSpellSpontaneousCombustion;
    for (int i=0; i<3; ++i) {
        battle.m_magicTerrain = i ? MAGIC_TERRAIN_MAGIC_PLAINS : MAGIC_TERRAIN_INVALID;
        actor.numTroops = i==2 ? 1 : 8;
        shotPower = i==2 ? 1 : 4;
        const int ordinary = battle.ComputeSpellDamage(spell,3,eMasteryExpert,NULL,NULL,NULL,combatManager::EstimateDamage);
        fireballs = 0;
        Era::instinctStart(battle);
        Era::instinctHarm(&actor,&victim,23);
        Era::instinctHarm(&actor,&victim,23);
        Era::instinctHarm(NULL,&victim,23);
        Era::instinctEnd();
        check(fireballs==2 && ordinary==battle.ComputeSpellDamage(spell,3,eMasteryExpert,NULL,NULL,NULL,combatManager::EstimateDamage),
              "Each hit uses the original shooter count and the next spell keeps its usual power");
    }
}

static void run()
{
    Headless::replace(SRandom, minimum);
    Headless::replace(launch_sample, sound);
    replaceMember(&TCombatWindow::combat_message, &View::line);
    replaceMember(&combatManager::CheckChangeSelector, &View::selector);
    void (combatManager::*effect)(int, army*, int, bool) = &combatManager::SpellEffect;
    replaceMember(effect, &View::picture);
    // The short player-name table in prepare() ends before the messages
    // that ShowSpellMessage formats for Curse and Sorrow.
    TTextResource* words = ResourceManager::GetText("genrltxt.txt");
    const bool loaded = words && words->GetNumberOfStrings() > GENERAL_TEXT_SPELL_TARGET_SUFFIX_FORMAT;
    check(loaded, "Load the creature spell messages for Curse and Sorrow");
    if (loaded) {
        const TTextResource* previous = GameText;
        GameText = words;
        answer(eCreatureMummy, false);
        answer(eCreatureMummy, true);
        answer(eCreatureBoneDragon, false);
        answer(eCreatureBoneDragon, false, false);
        GameText = previous;
    }
    ResourceManager::Dispose(words);

    TestBattle context;
    combatManager& battle = *context.battle;
    battle.currArmyGroup = battle.currControl = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    army& wight = battle.Armies[0][0];
    army& target = battle.Armies[1][0];
    wight.Init(eCreatureWight, 20, NULL, COMBAT_ATTACKER, 0, 86, 0);
    target.Init(eCreaturePikeman, 20, NULL, COMBAT_DEFENDER, 0, 87, 0);
    battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    battle.giNextActionGridIndex = target.gridIndex;
    Era::beginInstinct(battle);
    target.retaliationCount = 3;
    wight.retaliationCount = 1;
    target.spellInfluence[eSpellAntiMagic] = 1;
    target.spell_level[eSpellAntiMagic] = eMasteryExpert;
    Era::instinctStart(battle);
    Era::instinctEnd();
    check(target.retaliationCount==3,"The last round of Expert Anti-Magic stops a Wight's paralysis");
    target.spellInfluence[eSpellAntiMagic] = 0;
    sequence.erase();
    Era::instinctStart(battle);
    Era::instinctEnd();
    check(!target.retaliationCount, "The Wight stops retaliation once Anti-Magic expires despite the cached rank");
    battle.currControl = battle.currArmyGroup = COMBAT_DEFENDER;
    Era::instinctOver(battle);
    check(target.retaliationCount==3 && wight.retaliationCount==1 && sequence.empty(),
          "The Pikemen regain all three suppressed counters and slot zero keeps its own");
    battle.giNextAction = COMBAT_ACTION_CAST_SPELL;
    Era::instinctStart(battle);
    check(battle.giNextAction==COMBAT_ACTION_CAST_SPELL, "A pending wait preserves the hero's spell");
    Era::instinctEnd();
    Era::instinctOver(battle);
    battle.giNextAction = COMBAT_ACTION_ARMY_MELEE_ATTACK;
    battle.giNextActionGridIndex = wight.gridIndex;
    Era::instinctStart(battle);
    check(battle.giNextAction==COMBAT_ACTION_ARMY_WAIT, "The affected stack then waits instead of attacking");
    Era::instinctEnd();
    Era::instinctOver(battle);
    battle.giNextAction = COMBAT_ACTION_ARMY_MOVE;
    Era::instinctStart(battle);
    check(battle.giNextAction==COMBAT_ACTION_ARMY_MOVE, "The forced wait applies once");
    Era::instinctEnd();
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;

    wight.Init(eCreatureTroll, 3, NULL, COMBAT_ATTACKER, 0, 86, 0);
    wight.numTroops = 2;
    wight.sMonInfo.hitPoints = 1;
    battle.giNextAction = COMBAT_ACTION_ARMY_MOVE;
    Era::instinctStart(battle);
    Era::instinctEnd();
    Era::instinctOver(battle);
    check(wight.numTroops==3 && !wight.residualDamage,
          "The returning Troll keeps at least one hit point even with reduced health");
    venom(false);
    venom(true);
    lava();
}

} // namespace Instinct

namespace Arrivals {

static void secondRound(combatManager& battle)
{
    Era::clearRounds();
    battle.turn_number = 0;
    Era::countRound(battle);
    ++battle.turn_number;
    Era::countRound(battle);
}

static void ghosts(hero& own, Era::Visit& visit, Era::VisitResult& choice)
{
    if (!Era::unitAvailable(eCreatureGhost))
        return;
    visit.site = 57;
    visit.expanded = true;
    choice.severity = 16;
    choice.enemy = eCreatureGhost;
    armyGroup guards;
    Era::LandmarkBattle scene(own, visit, choice, guards);
    TestBattle context;
    combatManager& battle = *context.battle;
    battle.Armies[0][0].Init(eCreaturePikeman, 10, NULL, COMBAT_ATTACKER, 0, 1, 0);
    battle.Armies[1][0].Init(eCreatureGhost, 10, NULL, COMBAT_DEFENDER, 0, 99, 0);
    secondRound(battle);
    Era::battleAction(battle, Era::EnvironmentRound, NULL);
    check(battle.numArmies[1] == 1, "The Ghosts cannot enter the occupied corner or move to a nearby hex");
    ++battle.turn_number;
    Era::countRound(battle);
    Era::battleAction(battle, Era::EnvironmentRound, NULL);
    check(battle.numArmies[1] == 2 && battle.cell[15].get_army() == &battle.Armies[1][1] &&
          battle.Armies[1][1].armyType == eCreatureGhost && battle.Armies[1][1].numTroops == 30,
          "Thirty Ghosts appear in the next free corner in quick combat");
}

static const int fields[] = {60, 128, 90, 98};
static std::string order;

struct Chamber {
    void wave(SpellID spell, int, combatManager::TSpellCasterType source, int, TSkillMastery, i32)
    {
        check(source == combatManager::eCasterCreature && spell == eSpellDeathRipple,
              "The king casts Death Ripple before calling the reinforcements");
        order += 'W';
    }

    void redraw(TSpellEffectID spell, int reset)
    {
        combatManager& b = *gpCombatManager;
        check(spell == eSpellEffectNone && !reset && order == "W" &&
              b.cell[60].obstacleIndex < 0 && b.cell[128].obstacleIndex < 0 &&
              b.cell[90].obstacleIndex < 0 && b.cell[98].obstacleIndex < 0,
              "All four crypts are gone before the single redraw");
        order += 'R';
    }

    army* arrive(ECombatSide side, TCreatureType unit, int, int hex, int, int fade)
    {
        static const int corners[] = {4, 12, 174, 182};
        const bool lich = unit == eCreatureLich;
        const int index = int(order.size()) - (lich ? 2 : 1);
        check(unsigned(index) < 4 && side == COMBAT_DEFENDER && fade &&
              hex == (lich ? fields : corners)[index] && (lich || unit == eCreatureGhost),
              "Each reinforcement fades in on its assigned square in script order");
        order += lich ? 'L' : 'G';
        return &gpCombatManager->Armies[1][0];
    }
};

static void run()
{
    hero own;
    own.initialize(eHeroSolmyr);
    Era::Visit visit = {0};
    Era::VisitResult choice = {0};
    choice.quantity = 70;
    ghosts(own, visit, choice);
    TestBattle context;
    combatManager& battle = *context.battle;
    secondRound(battle);
    visit.site = 15;
    choice.severity = 1;
    choice.enemy = eCreaturePowerLich;
    armyGroup guards;
    Era::LandmarkBattle scene(own, visit, choice, guards);
    battle.SetupAndLoadObstacles();
    for (int i = 0; i < 4; ++i)
        check(battle.cell[fields[i]].obstacleIndex >= 0, "The Lich position is inside a crypt");
    army& king = battle.Armies[1][0];
    king.Init(eCreaturePowerLich, 1, NULL, COMBAT_DEFENDER, 0, 151, 0);
    army& visitor = battle.Armies[0][0];
    visitor.Init(eCreaturePowerLich, 30, NULL, COMBAT_ATTACKER, 0, 86, 0);
    for (int round=0; round<2; ++round) {
        king.retaliationCount = visitor.retaliationCount = 0;
        visitor.ResetRound();
        Era::battleAction(battle, Era::EnvironmentRound, NULL);
        king.ResetRound();
        check(king.retaliationCount == 5000 && visitor.retaliationCount == 1,
              "Only the Undead King renews unlimited retaliation after both sides reset");
    }
    battle.giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
    battle.currControl = battle.currArmyGroup = COMBAT_DEFENDER;
    battle.currArmyIndex = 0;
    replaceMember(&combatManager::CastSpell, &Chamber::wave);
    replaceMember(&combatManager::PowEffect, &Chamber::redraw);
    replaceMember(&combatManager::AddArmy, &Chamber::arrive);
    gConfig.QuickCombat = 0;
    Era::battleAction(battle, Era::ResolveOrder, &king, battle.giNextAction);
    check(order == "WRLLLL", "Four Liches arrive after Death Ripple and a single redraw");
    if (Era::unitAvailable(eCreatureGhost)) {
        ++battle.turn_number;
        Era::countRound(battle);
        order.erase();
        Era::battleAction(battle, Era::ResolveOrder, &king, battle.giNextAction);
        check(order == "WGGGG", "Four Ghosts arrive after the next Death Ripple");
    }
    gConfig.QuickCombat = 1;
    king.Init(eCreaturePowerLich, 1, NULL, COMBAT_DEFENDER, 0, 151, 0);
    check(king.retaliationCount == 1, "an identical replacement is not the original Undead King");
    Era::clearRounds();
}

} // namespace Arrivals

// 48 wog:2511-2513 and 2579. The extra arrows are ordinary hero spells.
// Observe the attempt that gets as far as the resistance animation.
namespace Altar {
static int failures, paid;
struct Resistance {
    void show(army* target, int spell)
    {
        check(target == &gpCombatManager->Armies[1][1] && spell == eSpellMagicBolt,
              "The Black Dragons resist the extra Magic Arrow");
        paid = gpCombatManager->Heroes[0]->mana;
        ++failures;
    }
};

static void run()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    hero own, foe;
    own.initialize(eHeroGier);
    own.playerOwner = 0;
    foe.initialize(eHeroSolmyr);
    foe.playerOwner = 1;
    if (!own.IsWieldingArtifact(eArtifactSpellbook))
        own.equip_artifact(eArtifactSpellbook, eArtifactSlotSpellbook);
    own.AddSpell(eSpellMagicBolt);
    own.mana = 15;
    foe.mana = 0;
    CSprite portrait("caster", RType_combat_hero, 64, 96);
    battle.cmbtHero[0] = &portrait;
    battle.Heroes[0] = &own;
    battle.Heroes[1] = &foe;
    battle.iPlayer[1] = 1;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.OnAntiMagicGarrison = false;
    battle.iSideSpellPower[0] = 6;
    battle.bSpellsCast[0] = 0;
    battle.Armies[0][0].Init(eCreaturePikeman, 10, &own, COMBAT_ATTACKER, 0, 87, 0);
    battle.numArmies[1] = 5;
    army* enemy = battle.Armies[1];
    enemy[0].Init(eCreatureFamiliar, 20, &foe, COMBAT_DEFENDER, 0, 97, 0);
    enemy[1].Init(eCreatureBlackDragon, 2, &foe, COMBAT_DEFENDER, 1, 99, 1);
    enemy[2].Init(eCreaturePikeman, 1, &foe, COMBAT_DEFENDER, 2, 131, 2);
    enemy[2].numTroops = 0;
    enemy[2].sMonInfo.attributes |= creatureDead;
    enemy[3].Init(eCreaturePikeman, 100, &foe, COMBAT_DEFENDER, 3, 131, 3);
    enemy[4].Init(eCreaturePikeman, 100, &foe, COMBAT_DEFENDER, 4, 148, 4);
    Era::clearRounds();
    battle.turn_number = 0;
    Era::countRound(battle);
    Era::store(Era::CaveWeek, own.id*3+2, 2);
    Era::battleAction(battle, Era::RoundBegins, NULL);
    const int cost = own.GetManaCost(eSpellMagicBolt, battle.ArmyGroups[1], battle.m_magicTerrain);
    const int hp = enemy[4].get_total_hit_points(false);
    const int primary = enemy[0].get_total_hit_points(false);
    const TSpellTraits& bolt = akSpellTraits[eSpellMagicBolt];
    const int damage = 6*bolt.m_power_factor + bolt.m_mastery_bonus[eMasteryNone];
    replaceMember(&combatManager::ShowSpellCastFailure, &Resistance::show);
    battle.giNextActionExtra = eSpellMagicBolt;
    Era::battleAction(battle, Era::AimHeroSpell, &battle.Armies[0][0], COMBAT_ACTION_CAST_SPELL,
                      COMBAT_ACTION_CAST_SPELL, 97, &enemy[0]);
    check(failures == 1 && paid == 115 - cost && own.mana == 15 && battle.bSpellsCast[0],
          "The altar lends 100 mana for the extra arrows and restores the original balance");
    check(cost == 5 && foe.mana == 3, "The three extra arrows each feed the Familiars, including the resisted arrow");
    check(enemy[0].get_total_hit_points(false) == primary && !enemy[2].numTroops &&
          enemy[3].get_total_hit_points(false) == hp - damage && enemy[4].get_total_hit_points(false) == hp - damage,
          "The altar skips the aimed stack and strikes each live Pikeman stack, including the one over a corpse");

    army& lich = enemy[5];
    battle.numArmies[1] = 6;
    lich.Init(eCreaturePowerLich, 10, &foe, COMBAT_DEFENDER, 5, 114, 5);
    const int health = lich.sMonInfo.hitPoints;
    battle.giNextAction = COMBAT_ACTION_ARMY_SHOOT_ATTACK;
    battle.giNextActionGridIndex = lich.gridIndex;
    Era::battleAction(battle, Era::BeforeOrder, &battle.Armies[0][0], battle.giNextAction);
    check(!lich.Is(creatureAlive) && !lich.get_spell_time(eSpellPoison),
          "The arrow altar alone gives no poison");
    Era::store(Era::CaveWeek, own.id*3+2, 1);
    Era::battleAction(battle, Era::RoundBegins, NULL);
    Era::battleAction(battle, Era::BeforeOrder, &battle.Armies[0][0], battle.giNextAction);
    check(!lich.get_spell_time(eSpellPoison) && lich.sMonInfo.hitPoints == health,
          "the venom altar cannot poison undead creatures");
    lich.Init(eCreatureIronGolem, 10, &foe, COMBAT_DEFENDER, 5, 114, 5);
    Era::battleAction(battle, Era::BeforeOrder, &battle.Armies[0][0], battle.giNextAction);
    check(!lich.get_spell_time(eSpellPoison), "the venom altar cannot poison constructs");
    battle.giNextActionGridIndex = enemy[4].gridIndex;
    Era::battleAction(battle, Era::BeforeOrder, &battle.Armies[0][0], battle.giNextAction);
    check(enemy[4].get_spell_time(eSpellPoison) == 3 && enemy[4].get_spell_level(eSpellPoison) == eMasteryBasic &&
          !enemy[0].get_spell_time(eSpellPoison), "only the living target is poisoned for three rounds");

    army& ally = battle.Armies[0][0];
    const int base = ally.sMonInfo.hitPoints;
    Era::store(Era::CaveWeek, own.id*3+1, 15);
    Era::store(Era::CaveWeek, own.id*3+2, 4);
    Era::battleAction(battle, Era::RoundBegins, NULL);
    check(ally.get_spell_time(eSpellBless) == 255 && ally.get_spell_time(eSpellTailWind) == 255 &&
          ally.get_spell_time(eSpellShield) == 255 && ally.get_spell_time(eSpellBloodLust) == 255 &&
          ally.sMonInfo.hitPoints == base*2 && ally.origHitPoints == base*2 &&
          !enemy[0].get_spell_time(eSpellBless),
          "The attacking Pikemen receive four pool spells and double health without blessing the defender");
    const int attack = ally.sMonInfo.attackSkill, defense = ally.sMonInfo.defenseSkill;
    const int speed = ally.sMonInfo.speed, start = ally.origSpeed;
    Era::store(Era::CaveWeek, own.id*3+2, 8);
    ++battle.turn_number;
    Era::countRound(battle);
    Era::battleAction(battle, Era::RoundBegins, NULL);
    check(ally.sMonInfo.attackSkill == attack+2 && ally.sMonInfo.defenseSkill == defense+2 &&
          ally.sMonInfo.speed == speed+2 && ally.origSpeed == start+2 && ally.origHitPoints == base*2,
          "The next altar bonus increases both speed values without doubling health a second time");
    Era::store(Era::CaveWeek, own.id*3+1, 0);
    Era::store(Era::CaveWeek, own.id*3+2, 0);
    battle.cmbtHero[0] = NULL;
    Era::clearRounds();
}
} // namespace Altar

// G2B_After wraps all of 0x4AD160. In computers.txt, "the weaker
// computer attacks", the rolls for losing a hero and restoring the AI
// theme precede both potions, rebirth and the henchman's training.
// Headless supplies the result of that fight and observes the calls
// around the rules whose effects we can check directly below.
static std::string order;
static hero* attacker;
static hero* defender;

struct Defeat {
    void fight(baseManager*)
    {
        check(gpCombatManager->Heroes[0] == attacker && gpCombatManager->Heroes[1] == defender,
              "The defending computer faces the bounty target");
        gpCombatManager->winner = COMBAT_WINNER_RIGHT;
        gpCombatManager->SkeletonsCreated = 0;
        defender->experience = hero::GetExperience(2);
        defender->DestroySiegeWeaponArtifact(eCreatureBallista);
        order += "fight ";
    }

    void removeHero(hero* who, int)
    {
        check(who == attacker && defender->Level == 2, "The winner levels before the loser leaves the map");
        who->playerOwner = NO_PLAYER;
        order += "loss ";
    }

    void returnToMap() {}
    void music() { order += "music "; }
};

static void endGame(int)
{
    check(!gbInCombat, "The check for game end sees a finished battle");
    order += "end ";
}

static int afterPotions;
static void towers(const town*)
{
    order += "towers ";
    SRand(2306);
    SRandom(0, 100);
    SRandom(0, 100);
    afterPotions = SRandom(0, 32767);
    SRand(2306);
}

static void rebirth(hero* loser)
{
    check(SRandom(0, 32767) == afterPotions,
          "Both potion checks run after training and before rebirth, even without any drinks");
    check(loser == attacker && loser->playerOwner == NO_PLAYER &&
          Era::read(Era::KarmicBattles, loser->id) == 9,
          "The rebirth check sees a defeated hero before the karma reset");
    order += "rebirth ";
}

static void henchmen(hero* left, hero* right)
{
    check(left == attacker && right == defender && Era::read(Era::KarmicBattles, left->id) == 1 &&
          Era::read(Era::PriceOnHead, left->id) == 20000,
          "Henchmen train after the loss of karma and before the bounty");
    order += "henchmen ";
}

static bool assassins(const Era::Listener&, const Era::BattleMemory&,
                      const Era::BattleReward& e, const Era::BattleRewardResult& r)
{
    const i32 remaining = gpGame->player[4].resources[GOLD];
    check(!Era::read(Era::PriceOnHead, attacker->id) &&
          remaining > 0 && remaining < 20000 && defender->IsWieldingArtifact(eArtifactBallista),
          "Field repairs spend the bounty before the assassins change hands");
    check(e.winner == defender->id && e.loser == attacker->id && e.followers == 3 && r.followers == 1 &&
          Era::read(Era::Achievements, e.winner * 16 + Era::Slayer) == 1,
          "The assassins change hands after Slayer credit");
    order += "assassins";
    return true;
}

static void aftermath()
{
    TestBattle context;
    gpAdvManager->map = &gpGame->worldMap;
    gpAdvManager->bCurHeroMobile = true;
    giCurPlayer = 5;
    gpCurPlayer = &gpGame->player[5];
    gpCurPlayer->currHero = eHeroNone;
    gpGame->playerDead[4] = false;
    gpGame->player[4].resources[GOLD] = 0;
    attacker = mapHero(eHeroSorsha, 5, 1, eSecSkillOffense, eMasteryBasic);
    defender = mapHero(eHeroRion, 4, 1, eSecSkillBattlefieldBallistics, eMasteryBasic);
    attacker->heroArmy.Initialize();
    attacker->heroArmy.Add(eCreaturePikeman, 5, 0);
    defender->heroArmy.Initialize();
    defender->heroArmy.Add(eCreatureArchangel, 10, 0);
    defender->mapX = defender->mapY = 5;
    defender->mapZ = 0;
    Era::BattlePreparation mode(attacker, 4);
    mode.route(attacker, defender, &attacker->heroArmy, &defender->heroArmy);
    check(mode.fullBattle() && defender->Level == 1 &&
          defender->equip_artifact(eArtifactBallista, eArtifactSlotWarMachine1),
          "An inexperienced defender brings a Ballista to a played computer battle");
    Era::store(Era::KarmicBattles, attacker->id, 9);
    Era::store(Era::PriceOnHead, attacker->id, 20000);

    replaceMember(&executive::CallManager, &Defeat::fight);
    replaceMember(&mouseManager::SetPointer, &Stage::point);
    replaceMember(&mouseManager::ShowPointer, &Stage::show);
    replaceMember(&advManager::HeroLoses, &Defeat::removeHero);
    replaceMember(&game::ShowComputerScreen, &Defeat::returnToMap);
    replaceMember(&game::TurnOnAIMusic, &Defeat::music);
    Headless::replace(CheckEndGame, endGame);
    Headless::replace(Era::trainBesieged, towers);
    Headless::replace(Era::fallen, rebirth);
    Headless::replace(Era::trainHenchmen, henchmen);
    Era::store(Era::AssassinsHired, attacker->id, 3);
    Headless::replace(Era::awardFollowers, assassins);

    const int result = gpAdvManager->DoCombat(defender->get_location(), attacker, &attacker->heroArmy,
                                              4, NULL, defender, &defender->heroArmy, 123, true, false);
    check(result == COMBAT_WINNER_RIGHT &&
          order == "fight loss music end towers rebirth henchmen assassins",
          "The complete battle finishes before the WoG and ERA aftermath handlers run in order");
}

} // namespace FindBattle
