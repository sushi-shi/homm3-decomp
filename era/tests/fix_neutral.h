// Restore the trigger mask that the headless pack drops without its sprite.
static void checkOpeningPromotion()
{
    NewfullMap& map=gpGame->worldMap;
    if (!Era::hasTemplate(MONSTER,eCreaturePikeman) ||
        !Era::hasTemplate(MONSTER,eCreatureLightCrossbowman)) {
        check(false,"Both opening promotion templates are installed");
        return;
    }
    const int sprites=map.Sprites.size();
    CSprite blank("promotion",RType_advobj,32,32);
    for (int id=0;id<=2;id+=2) {
        CObjectType& shape=*map.get_type(MONSTER,id);
        shape.Width=shape.Height=1;
        const unsigned trigger=CObjectType::_getBitPos(0,0);
        shape.PlacementMask.set(trigger);
        shape.PassableMask.reset(trigger);
        shape.TriggerMask.reset();
        shape.TriggerMask.set(trigger);
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
    }
    map.set_base_type_ids();
    const type_point place(1,1,0);
    const int square=Era::tile(place);
    ExtraInfoUnion neutral;
    neutral.extraInfo=0;
    neutral.monster_info.qty=100;
    neutral.monster_info.disposition=4;
    gpGame->InsertObject(place.x,place.y,0,MONSTER,eCreaturePikeman,neutral.extraInfo);
    Era::store(Era::MonsterLoot,square,eArtifactRingOfLife+1);
    Era::store(Era::NeutralOwner,square,3);
    const int day=gpGame->day, week=gpGame->week, month=gpGame->month;
    const signed char dead=gpGame->playerDead[0];
    gpGame->playerDead[0]=0;
    gpGame->day=gpGame->week=gpGame->month=1;
    SRand(13); // 8 out of 100, followed by one tier.
    Era::TurnOrder(Era::TurnPhaseReady,0,false).before(2700);
    check(gpGame->get_cell(place)->objectIndex==eCreaturePikeman,
          "A later player neither promotes nor rolls for the opening stack");
    Era::TurnOrder(Era::TurnPhaseReady,0,true).before(2700);
    const NewmapCell& promoted=*gpGame->get_cell(place);
    const int total=100*akCreatureTypeTraits[eCreaturePikeman].baseFightValue;
    const int unit=akCreatureTypeTraits[eCreatureLightCrossbowman].baseFightValue;
    check(promoted.objectIndex==eCreatureLightCrossbowman && unit>0 &&
          promoted.monster_info.qty==(3*total+2*unit)/(3*unit) && promoted.monster_info.disposition==10 &&
          Era::monsterGiftAt(place)==eArtifactRingOfLife && !Era::read(Era::NeutralOwner,square),
          "Opening promotion changes type and count, keeping the prize but clearing the old owner");
    gpGame->day=day;
    gpGame->week=week;
    gpGame->month=month;
    gpGame->playerDead[0]=dead;
    map.Sprites.resize(sprites);
}

// WoG neutral units with Commanders enabled.
static void checkFixNeutral()
{
    const type_point p(5,6,0);
    NewmapCell& cell = *gpGame->get_cell(p);
    NewmapCell original = cell;
    const int index = gpGame->creature_banks.size();
    gpGame->creature_banks.resize(index+1);
    type_creature_bank& bank = gpGame->creature_banks[index];
    bank.guards.Initialize();
    bank.guards.Add(eCreatureRogue, 6, 0);
    bank.reward_creature = eCreatureNone;
    bank.reward_creatures = 0;
    memset(bank.resources,0,sizeof(bank.resources));
    cell.type = CREATURE_BANK;
    cell.is_trigger = 1;
    cell.extraInfo = 0;
    cell.creature_bank_info.index = index;
    runMapDay(8);
    check(bank.guards.numTroops[0] == 7 && bank.guards.GetNumArmies() == 6,
          "Townless guards grow without hiring an attacking Astral Spirit");
    bank.guards.Initialize();
    bank.guards.Add(eCreatureRogue, 6, 0);
    bank.guards.Add(eCreaturePikeman, 6, 1);
    runMapDay(8);
    check(bank.guards.armies[6] == eCreatureCommanderDefender && bank.guards.numTroops[6] == 1,
          "The first faction among the two guard leaders supplies the defending Commander");
    bank.guards.Initialize();
    runMapDay(8);
    check(!bank.guards.HasCreatures(), "An empty bank recruits no guards or Commander");
    gpGame->creature_banks.resize(index);
    cell = original;
    checkOpeningPromotion();
}

namespace FixNeutral {
static void henchChoice(hero* who)
{
    const int player = giCurPlayer;
    giCurPlayer = who->playerOwner = 0;
    Headless::silence();
    Era::resetHench(who->id);
    Era::askHench(who,true);
    Era::Henchman n;
    check(Headless::heard("Do you wish to select") && Era::henchState(who->id,n) && n.status==0,
          "The default choice leaves a new hero eligible for a henchman reminder");
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    Era::askHench(who,true);
    check(Headless::answers.empty() && Era::henchState(who->id,n) && n.status==1,
          "Declining the initial reminder explicitly still turns it off");
    check(Era::selectHench(who,0,true) && Era::henchState(who->id,n) && n.status==2,
          "A hero who disabled reminders can still enlist");
    n.experience = 431;
    n.banner = 8;
    Era::saveHenchman(who->id,n);
    check(Era::henchPanel(who,false) && Era::henchState(who->id,n) && n.status==2 &&
          n.experience==431 && n.banner==8 && who->heroArmy.numTroops[0]==2,
          "NO THANKS keeps the henchman and banner without consuming a creature");
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::answers.push_back(8);
    check(Era::henchPanel(who,false) && Headless::answers.empty() &&
          Era::henchState(who->id,n) && n.status==1 && n.unit<0 && n.banner<0 && !n.experience,
          "Only the dismissal row sends away the existing henchman");
    Headless::silence();
    giCurPlayer = player;
}

static void henchBanner(int id,int* options)
{
    hero& first = *gpGame->GetHero(THeroID(id));
    const THeroID other = eHeroLordHaart;
    hero& second = *gpGame->GetHero(other);
    Era::Henchman n = {0};
    n.unit = eCreaturePikeman;
    n.status = 2;
    n.stackXP = 800;
    n.experience = 431;
    n.banner = 8;
    Era::saveHenchman(id,n);
    n.banner = 0;
    Era::saveHenchman(other,n);
    options[7] = 1;
    Era::recordHench(options);
    Era::carryHero(first);
    Era::carryHero(second);
    Era::clearMapState();
    {
        TGzFile save("state-test.gz","wb6");
        check(Era::saveState(&save), "Save a campaign with free henchman banners");
    }
    Era::clearState();
    {
        TGzFile save("state-test.gz","rb");
        check(Era::loadState(&save), "Load the returning henchmen and their banner choices");
    }
    Era::transferHero(first,first,0);
    Era::transferHero(second,second,0);
    check(Era::henchState(id,n) && n.banner==8 && n.experience==431 && !n.stackXP &&
          Era::henchState(other,n) && n.banner==0,
          "Both first and last free banner effects survive the chapter save independently");
    options[7] = 0;
    Era::recordHench(options);
    Era::carryHero(first);
    Era::clearMapState();
    Era::transferHero(first,first,0);
    check(Era::henchState(id,n) && n.banner==-1 && n.unit==eCreaturePikeman && n.experience==431,
          "A paid banner cannot carry over a previous chapter's free choice");
}
}

// Enhanced Henchmen, including computer players without an eligible recruit.
static void checkFixHenchmen()
{
    hero* who = gpGame->GetHero(eHeroRion);
    hero old = *who;
    who->playerOwner = 5;
    who->heroArmy.Initialize();
    who->experience = 10000;
    gpGame->player[5].isHuman = false;
    Era::resetHench(who->id);
    int options[9] = {6,0,5,10,1,1000,1,0,0};
    Era::recordHench(options);
    TestBattle match;
    combatManager& battle = *match.battle;
    battle.Heroes[0] = who;
    battle.iPlayer[0] = 5;
    Era::Henchman n;
    Era::putHenchmen(battle);
    Era::finishHenchmen(battle);
    Era::trainHenchmen(who,NULL);
    check(Era::henchState(who->id,n) && n.unit<0 && n.experience==0,
          "The same AI hero XP before and after combat gives no henchman XP");
    Era::putHenchmen(battle);
    Era::finishHenchmen(battle);
    who->experience += 10000;
    who->playerOwner = -1;
    Era::trainHenchmen(who,NULL);
    check(Era::henchState(who->id,n) && n.unit<0 && n.experience==110,
          "An AI pupil keeps the 1000 percent setting and only this battle's gain after hero removal");
    who->playerOwner = 5;
    who->heroArmy.Add(eCreatureUnicorn,3,0);
    for (int hex=20; hex<=21; ++hex) {
        army& guard = battle.Armies[1][0];
        guard.Init(eCreaturePikeman,18,NULL,COMBAT_DEFENDER,0,hex,0);
        Era::putHenchmen(battle);
        check(!Era::isHench(&guard) && guard.numTroops==18 && guard.origNumTroops==18 &&
              battle.cell[hex].get_army()==&guard && battle.numArmies[0]==1,
              "Both hexes of a wide henchman must be free and the original occupant stays intact");
        Era::finishHenchmen(battle);
        who->experience += 10000;
        Era::trainHenchmen(who,NULL);
        check(Era::henchState(who->id,n) && n.unit==eCreatureUnicorn && n.status==2 && n.experience==110,
              "An undeployed companion survives without a reward");
        battle.cell[hex].armyGroup = battle.cell[hex].armyIndex = -1;
    }
    Era::putHenchmen(battle);
    check(battle.numArmies[0]==2 && battle.cell[20].HasArmy() && battle.cell[21].HasArmy() &&
          battle.cell[20].get_army()==battle.cell[21].get_army() && Era::isHench(battle.cell[20].get_army()),
          "The same companion deploys over two free hexes");
    Era::finishHenchmen(battle);
    Era::trainHenchmen(who,NULL);
    FixNeutral::henchChoice(who);
    FixNeutral::henchBanner(who->id,options);
    *who = old;
}
