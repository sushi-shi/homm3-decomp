// The map and hero windows call these handlers with the current player's hero.
namespace ReachOptions {

static int primaryUpdates;

static void primaryUpdate()
{
    ++primaryUpdates;
}

static void checkScholar(hero* who)
{
    Headless::replace(Era::refreshDialog, primaryUpdate);
    const int attack = who->GetStoredPrimarySkill(ePriSkillAttack);
    Era::store(Era::PrimaryCredit, who->id, 275);
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(Era::primaryClick(who, ePriSkillAttack, MESSAGE_MODIFIER_SHIFT) && !primaryUpdates &&
          Headless::heard("Available skill points: 2") &&
          Headless::firstIcon.resource == RES_PRIMARY_SKILL_ATTACK && Headless::firstIcon.qualifier == 2 &&
          Era::read(Era::PrimaryCredit, who->id) == 275 && who->GetStoredPrimarySkill(ePriSkillAttack) == attack,
          "Declining a primary skill purchase preserves both whole points and the Scholar fraction");
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("1", false));
    check(Era::primaryClick(who, ePriSkillAttack, MESSAGE_MODIFIER_SHIFT) && !primaryUpdates &&
          Headless::lines.empty() && Era::read(Era::PrimaryCredit, who->id) == 275 &&
          who->GetStoredPrimarySkill(ePriSkillAttack) == attack,
          "Cancelling the quantity after accepting the price changes neither skill nor credit");
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("9"));
    check(Era::primaryClick(who, ePriSkillAttack, MESSAGE_MODIFIER_SHIFT) && primaryUpdates == 1 &&
          Headless::heard("How many skill points to add?") &&
          Era::read(Era::PrimaryCredit, who->id) == 75 && who->GetStoredPrimarySkill(ePriSkillAttack) == attack + 2,
          "Entering more than the displayed credit spends just the two available points on Attack");
    Headless::silence();
    check(Era::primaryClick(who, ePriSkillAttack, MESSAGE_MODIFIER_SHIFT) && primaryUpdates == 1 &&
          Headless::heard("do not have any free skill points") &&
          Era::read(Era::PrimaryCredit, who->id) == 75 && who->GetStoredPrimarySkill(ePriSkillAttack) == attack + 2,
          "The last three quarters cannot buy another point");
    who->SetPrimarySkill(ePriSkillAttack, 98);
    Era::store(Era::PrimaryCredit, who->id, 275);
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("2"));
    check(Era::primaryClick(who, ePriSkillAttack, MESSAGE_MODIFIER_SHIFT) && primaryUpdates == 2 &&
          Headless::heard("Available skill points: 1") &&
          Era::read(Era::PrimaryCredit, who->id) == 175 && who->GetStoredPrimarySkill(ePriSkillAttack) == 99,
          "The purchase dialog offers and spends only the last usable point");
    Headless::silence();
    check(Era::primaryClick(who, ePriSkillAttack, MESSAGE_MODIFIER_SHIFT) && primaryUpdates == 2 &&
          Headless::heard("Available skill points: 0") && !Headless::heard("How many skill points to add?") &&
          Era::read(Era::PrimaryCredit, who->id) == 175 && who->GetStoredPrimarySkill(ePriSkillAttack) == 99,
          "At the cap a hero keeps the credit for other skills");
    who->SetPrimarySkill(ePriSkillAttack, attack + 2);
    Era::store(Era::PrimaryCredit, who->id, 75);
}

static void checkOrders(hero* who)
{
    message click;
    click.id = MESSAGE_WIDGET;
    click.codeX = widget::WIDGET_SELECT;
    click.codeY = THeroScreenWindow::PORTRAIT_ID;
    click.qualifier = MESSAGE_MODIFIER_SHIFT;
    holding_artifact.type = eArtifactNone;
    Headless::silence();
    check(Era::screenInput(Era::HeroScreen, click, who) && Headless::heard("not accompanied") &&
          !Era::read(Era::AssassinsIdle, who->id), "Shift-click explains an empty detachment without artwork");
    Era::store(Era::AssassinsHired, who->id, 3);
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(Era::screenInput(Era::HeroScreen, click, who) && Headless::answers.empty() &&
          !Era::read(Era::AssassinsIdle, who->id), "Declining a pause keeps all three assassins on duty");
    Headless::silence();
    check(Era::screenInput(Era::HeroScreen, click, who) && Headless::heard("Do you want to disallow Assassins") &&
          Era::read(Era::AssassinsIdle, who->id), "The owner can order the assassins to stay out of battle");
    Headless::silence();
    who->playerOwner = 5;
    check(Era::screenInput(Era::HeroScreen, click, who) && Headless::heard("detachment of loyal") &&
          !Headless::heard("Do you want") && Era::read(Era::AssassinsIdle, who->id) &&
          !Era::primaryClick(who, ePriSkillAttack, MESSAGE_MODIFIER_SHIFT),
          "Another player can inspect the detachment but cannot issue orders or spend skill points");
    who->playerOwner = 0;
    Headless::silence();
    check(Era::screenInput(Era::HeroScreen, click, who) && Headless::heard("Do you want to allow Assassins") &&
          !Era::read(Era::AssassinsIdle, who->id) && Era::read(Era::AssassinsHired, who->id) == 3,
          "The same three assassins return to duty");
}

static void checkRelease(hero* who)
{
    type_point place(4, 5, 0);
    NewmapCell* group = gpGame->get_cell(place);
    group->type = MONSTER;
    group->objectIndex = eCreaturePikeman;
    group->extraInfo = 0;
    group->monster_info.qty = 10;
    who->SSLevel[eSecSkillLearning] = eMasteryBasic;
    const int before = who->experience;
    Headless::silence();
    {
        Era::AdventureVisit meeting(*who, *group, place, true);
        check(meeting.enter(), "Entering the monster encounter");
        Era::resolveMonsters(Era::MonsterDefeated, place);
        meeting.finish();
    }
    {
        Era::AdventureVisit meeting(*who, *group, place, true);
        check(meeting.enter(), "Entering the monster encounter");
        who->heroArmy.Add(eCreaturePikeman, 10, 0);
        Era::resolveMonsters(Era::MonsterRecruited, place);
        meeting.finish();
    }
    check(who->experience == before && Headless::said.empty(),
          "Fighting or recruiting the Pikemen earns no reward for letting them go");
    {
        Era::AdventureVisit meeting(*who, *group, place, true);
        check(meeting.enter(), "Entering the monster encounter");
        Era::resolveMonsters(Era::MonsterRecruited, place);
        meeting.finish();
    }
    check(who->experience == before && Headless::said.empty(),
          "Dismissing all recruits from a full army gives no release experience");
    {
        Era::AdventureVisit meeting(*who, *group, place, true);
        check(meeting.enter(), "Entering the monster encounter");
        Era::resolveMonsters(Era::MonsterFled, place);
        meeting.finish();
        meeting.finish();
    }
    check(who->experience == before + 63 && Headless::heard("without bloodshed") &&
          Headless::firstIcon.resource == RES_EXPERIENCE && Headless::firstIcon.qualifier == 63,
          "Letting ten Pikemen escape on Hard gives 60 percent of their 100 HP plus Basic Learning");
}

static void checkDwelling()
{
    const int id = gpGame->generatorPool.size();
    gpGame->generatorPool.resize(id + 1);
    generator& home = gpGame->generatorPool[id];
    home.genClass = CREATURE_GENERATOR_1;
    home.genType = 0;
    home.mapX = 7; home.mapY = 6; home.mapZ = 0;
    home.Initialize(0);
    home.population[0] = 11;
    home.guards.Initialize();
    home.guards.Add(home.type[0], 4, 0);
    NewmapCell* tile = gpGame->worldMap.cell(7, 6, 0);
    tile->type = CREATURE_GENERATOR_1;
    tile->is_trigger = true;
    const char* name = gCreatureGenerator1Names[0];
    const char* color = gOwnedByColor[0];
    gCreatureGenerator1Names[0] = "Guardhouse";
    gOwnedByColor[0] = "Red";
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(Era::divest(tile) && Headless::heard("{Guardhouse}\n\nRed") && Headless::heard("give up ownership") &&
          home.get_owner() == 0 && home.population[0] == 11 && home.guards.numTroops[0] == 4,
          "Declining to give up the dwelling leaves its flag, stock and guards alone");
    Headless::silence();
    check(Era::divest(tile) && home.get_owner() == NO_PLAYER && !home.population[0] &&
          home.guards.armies[0] == home.type[0] && home.guards.numTroops[0] == 15,
          "Giving up the dwelling adds its recruits to the matching guards and removes the flag");
    Headless::silence();
    check(!Era::divest(tile) && Headless::said.empty(), "The former owner cannot relinquish a neutral dwelling");
    gCreatureGenerator1Names[0] = name;
    gOwnedByColor[0] = color;
}

static void checkHiring(hero* who)
{
    type_point guild(9, 6, 0);
    gpGame->get_cell(type_point(8, 7, 0))->type = NOTHING;
    gpGame->sMapHeader.teamInfo[0] = 0;
    gpGame->sMapHeader.teamInfo[5] = 1;
    Era::store(Era::OfferedBand, 0, eCreaturePikeman + 1);
    // On day one the guild has 7 * 7 / 2 Pikemen, at 24 * 60 / 25 gold.
    i32& gold = gpGame->player[0].resources[GOLD];
    gold = 56;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_2);
    Headless::answers.push_back(1);
    check(Era::freelancers(who, guild, true) && Headless::heard("enough gold to afford these freelancers") &&
          gold == 56 && Era::read(Era::OfferedBand, 0) == eCreaturePikeman + 1,
          "One gold short, the guild keeps the band on offer");
    gold = 57;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_CHOICE_2);
    Headless::answers.push_back(1);
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(Era::freelancers(who, guild, true) && Headless::heard("Will you hire these freelancers") &&
          Headless::heard("Please return") && gold == 57 && Era::read(Era::OfferedBand, 0) == eCreaturePikeman + 1,
          "Exactly 57 gold reaches confirmation and cancelling there keeps the band and the money");
}

// Keep the visit open while the guardian takes a turn. In place of the
// adventure manager's battle window, use the same Init and guard calls as
// LoadArmies, then let the game's action, mirror and death paths run.
struct GuardianFight {
    int battle(hero* who, TCreatureType kind, int* count, NewmapCell*, type_point place,
               TCreatureType, int, int, TCreatureType, int, int, Era::MonsterEncounter*)
    {
        combatManager& b = *gpCombatManager;
        b.bBattleOver = 0;
        b.Heroes[0] = who;
        b.currControl = b.currArmyGroup = COMBAT_DEFENDER;
        b.currArmyIndex = 0;
        b.giNextAction = COMBAT_ACTION_ARMY_DEFENSE;
        b.giNextActionGridIndex = combatManager::INVALID_HEX_INDEX;
        b.Armies[0][0].Init(eCreaturePikeman, 10, who, COMBAT_ATTACKER, 0, 87, 0);
        army& guard = b.Armies[1][0];
        guard.Init(kind, *count, NULL, COMBAT_DEFENDER, 0, 97, 0);
        Era::guard(guard);
        Era::actionSetup(b, place);
        check(kind == eCreatureSkeletonWarrior && *count == 1 && guard.sMonInfo.hitPoints == 306 &&
              guard.sMonInfo.m_numSpells == 3 && guard.Is(creatureFreeAttack) && !guard.Is(creatureTwoAttacks),
              "On day one on Hard a treasure has one 306 HP guardian with no retaliation and three charges");
        // A single open neighbor of the guardian. The mirror and its
        // replacement must use the same hex and stack slot.
        b.gAdjacentIndex[97][COMBAT_DIRECTION_NORTHEAST] = 80;
        b.gAdjacentIndex[80][COMBAT_DIRECTION_SOUTHWEST] = 97;
        guard.Damage(8);
        Era::beforeAction(b);
        army* raised = b.cell[80].get_army();
        check(raised && raised == &b.Armies[1][1] && raised->armyType == eCreatureSkeleton &&
              raised->numTroops == 59 && raised->Is(creatureFreeAttack) && !raised->Is(creatureClone) &&
              guard.sMonInfo.m_numSpells == 3,
              "The wounded guardian calls one skeleton per five remaining HP and keeps the charge during the action");
        Era::actionEnds(b);
        check(guard.sMonInfo.m_numSpells == 2, "Finishing the guardian's action consumes one charge");
        Era::afterAction(b);
        return COMBAT_WINNER_RIGHT;
    }
};

static void checkGuardian(hero* who)
{
    TestBattle context;
    replaceMember(&advManager::CombatMonsterEvent, &GuardianFight::battle);
    type_point place(11, 6, 0);
    NewmapCell* corpse = gpGame->get_cell(place);
    corpse->type = DEAD_GUY;
    corpse->SetSkeleton(0, false, eArtifactNone);
    Headless::silence();
    check(Era::skeleton(who, corpse, place) && Headless::said.empty(), "An empty corpse has no guardian");
    corpse->SetSkeleton(0, true, eArtifactCentaursAxe);
    Headless::answers.push_back(DIALOG_RETURN_CANCEL);
    check(!Era::skeleton(who, corpse, place) && Headless::heard("decent artifact") &&
          Headless::firstIcon.resource == RES_MONSTER && Headless::firstIcon.qualifier == eCreatureSkeletonWarrior &&
          corpse->SkeletonHasTreasure(), "Refusing to fight leaves the Centaur's Axe under guard");
    Headless::silence();
    check(!Era::skeleton(who, corpse, place) && context.battle->Armies[1][0].armyType == eCreatureSkeletonWarrior &&
          corpse->SkeletonHasTreasure(), "The corpse cannot be looted while its guardian wins");
}

static int payments;

static void hirePayment()
{
    ++payments;
    check(Headless::said.empty() && gpCurPlayer->resources[GOLD] == 0,
          "The assassins' fee reaches the resource bar before their reply");
}

static bool hireWindow(int kind, Era::WindowState&, Era::WindowDriver* driver)
{
    if (kind != Era::WindowKindNightTwo || !driver)
        return false;
    Era::Window click = {0};
    static Era::WindowResult reply;
    click.window = kind;
    click.action = Era::WindowActionRelease;
    click.item = Headless::nextAnswer(1);
    driver->answer(click, reply);
    return reply.close == Era::WindowCloseAccept;
}

static void checkNightHire()
{
    const type_point place(8, 9, 0);
    NewmapCell* cell = gpGame->get_cell(place);
    cell->type = NOTHING;
    cell->GroundSet = eTerrainGrass;
    cell->Passable = true;
    cell->IsBlocked = cell->is_trigger = false;
    hero* who = gpGame->GetHero(eHeroGem);
    who->initialize(eHeroGem);
    who->playerOwner = 0;
    who->mapX = place.x;
    who->mapY = place.y;
    who->mapZ = 0;
    gpCurPlayer = &gpGame->player[0];
    gpCurPlayer->resources[GOLD] = 500;
    gbGoSolo = false;
    bool (*show)(int, Era::WindowState&, Era::WindowDriver*) = Era::showWindow;
    Headless::replace(show, hireWindow);
    Headless::replace(Era::refreshMapResources, hirePayment);
    Era::NightSite contract = {8, GOLD, 500, -1, -1, 18};
    Headless::silence();
    Headless::answers.push_back(2);
    check(Era::plantNight(place, contract) && patrolNight(who, true) &&
          !payments && gpCurPlayer->resources[GOLD] == 500 && !Era::read(Era::AssassinsHired, who->id) &&
          Headless::heard("a barely audible rustle") && Headless::heard("what had just happened"),
          "Declining the contract leaves the resource bar alone");
    Headless::silence();
    check(Era::plantNight(place, contract) && patrolNight(who, true) &&
          payments == 1 && Era::read(Era::AssassinsHired, who->id) == 18 && Headless::said.size() == 1,
          "The purchase refreshes gold once and confirms that the assassins joined");
}

static void checkOptions()
{
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    gpGame->sSetup.difficulty = 2;
    hero* who = gpGame->GetHero(eHeroCuthbert);
    who->playerOwner = 0;
    who->experience = 0;
    who->heroArmy.Initialize();
    checkScholar(who);
    checkOrders(who);
    checkRelease(who);
    checkDwelling();
    checkHiring(who);
    checkGuardian(who);
    checkNightHire();
}

} // namespace ReachOptions
