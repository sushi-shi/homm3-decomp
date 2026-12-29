#include "era_bonus_table.h"
#include "era_frame.h"
#include "era_window.h"

namespace FixCommanders {

static int promotions;

static Era::CommanderReply takeLesson(const Era::CommanderView& view, int& number)
{
    ++promotions;
    if (view.npc->level == 1) {
        check(view.leveled && view.count == 2 && view.choices[0] == 4 && view.choices[1] == 3,
              "The higher priority lesson offers Magic and Damage");
        if (!view.npc->stones[0]) {
            Era::Commander live = {0};
            Era::commanderState(view.who,live);
            live.stones[0] = 1;
            Era::saveCommander(view.who->id,live);
        }
    } else {
        check(view.leveled && view.npc->level == 2 && view.count == 5 && view.choices[0] == 0,
              "The usual lesson takes over after a duplicate choice");
    }
    number = 0;
    return Era::CommanderClosed;
}

static bool buyLesson(int kind, Era::WindowState& state, Era::WindowDriver* driver)
{
    if (!driver || kind != Era::WindowKindCommanderSpells)
        return false;
    Era::Window e = {0};
    static Era::WindowResult r;
    memset(&r,0,sizeof(r));
    e.window = kind;
    e.action = Era::WindowActionRelease;
    e.item = 3;  // Arch Mage's third picture, Magic Arrow
    i32& gold = gpGame->player[state.player].resources[GOLD];
    gold = 10000;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::expectedReport = "commander_drill onHeroCommand: Commander spell terms changed";
    driver->answer(e,r);
    check(Headless::expectedReport.empty() && Headless::answers.empty() && gold == 10000 &&
          !Era::careerValue(state.subject,Era::SpellPurchase+15) && !Era::careerValue(state.subject,Era::OfficerSpellId),
          "A price switch cannot charge the hero or unlock the spell");

    // The fourth checkbox already belongs to this Arch Mage. A malformed
    // request to select Magic Arrow falls through to the valid choice.
    Era::setCareerValue(state.subject,Era::SpellPurchase+16,1);
    Headless::expectedReport = "commander_drill onHeroCommand: invalid Commander spell choice";
    e.item = 43;
    driver->answer(e,r);
    check(Headless::expectedReport.empty() && gold == 10000 &&
          Era::careerValue(state.subject,Era::OfficerSpellId) == 17,
          "The confirmed selection must match the clicked spell");
    Headless::expectedReport = "commander_drill onHeroCommand: invalid Commander spell choice";
    driver->answer(e,r);
    check(Headless::expectedReport.empty() && !Era::careerValue(state.subject,Era::OfficerSpellId),
          "Checking the same spell restores the default without a payment");
    return true;
}

static int selectedClass;
static town* lostTown;
static int chooseCommander(const char*, const char* const*, int count, int start)
{
    check(count == 11 && !start,"The hire offers nine classes, Automatic and Cancel");
    if (lostTown)
        lostTown->playerOwner = 5;
    return selectedClass;
}

static void recruitment()
{
    hero* visitor = gpGame->GetHero(eHeroCuthbert);
    visitor->playerOwner = 0;
    CommanderStop stop(visitor);
    town& city = stop.city();
    city.townType = eTownFortress;
    city.playerOwner = city.mageLevel = 0;
    Era::Commander c = {0};
    if (!Era::commanderState(visitor,c)) {
        check(false,"The town has an eligible Commander applicant");
        return;
    }
    c.status = 0;
    c.lessons = 8;
    Era::saveCommander(visitor->id,c);
    Era::store(Era::CommanderDue,visitor->id,300);
    i32& gold = gpGame->player[0].resources[GOLD];
    gold = 1500;
    Headless::silence();
    Headless::replace(Era::askRadio,chooseCommander);
    selectedClass = 10;
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(!Era::commanderTown(visitor,&city,true) && gold == 1500 &&
          Era::commanderState(visitor,c) && !c.status && Era::read(Era::CommanderDue,visitor->id) == 300,
          "Cancelling the class choice preserves the wallet, the applicant and pending XP");
    selectedClass = eTownDungeon;
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::expectedReport = "commander_drill onTownCommand: Commander offer changed after choosing a class";
    check(!Era::commanderTown(visitor,&city,true) && Headless::expectedReport.empty() && gold == 1500 &&
          Era::commanderState(visitor,c) && !c.status, "A new price cannot replace the accepted quote");
    city.townType = eTownCastle;
    lostTown = &city;
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::expectedReport = "commander_drill onTownCommand: Commander offer no longer current";
    check(!Era::commanderTown(visitor,&city,true) && Headless::expectedReport.empty() && gold == 1500 &&
          Era::commanderState(visitor,c) && !c.status, "Changing the town owner invalidates the offer");
    lostTown = NULL;
    city.playerOwner = 0;
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::commanderTown(visitor,&city,true) && gold == 1450 && Era::commanderState(visitor,c) &&
          c.status == 1 && c.faction == eTownDungeon && c.lessons == 8 && c.experience == 123 &&
          !Era::read(Era::CommanderDue,visitor->id), "Only the accepted hire changes the Commander and costs gold");
    c.status = 0;
    Era::saveCommander(visitor->id,c);
    selectedClass = 9;
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::commanderTown(visitor,&city,true) && gold == 1400 && Era::commanderState(visitor,c) &&
          c.faction == eTownCastle && c.experience == 124 && Headless::answers.empty(),
          "Automatic keeps the hero's class and only one earlier hire in the listener's memory");
}

static void progress()
{
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    recruitment();
    hero* lead = gpGame->GetHero(eHeroGier);
    lead->playerOwner = 0;
    Era::Commander c = {0};
    if (!Era::commanderState(lead,c)) {
        check(false,"Read the starting Commander before his first lesson");
        return;
    }
    c.faction = eTownRampart;
    c.level = c.experience = 0;
    Era::saveCommander(lead->id,c);
    const int gold = gpCurPlayer->resources[GOLD];
    const char* invalid = "commander_drill onCommanderProgress: invalid Commander progress";
    Headless::expectedReport = invalid;
    Era::commanderXP(lead,17,false);
    check(Headless::expectedReport.empty() && gpCurPlayer->resources[GOLD] == gold &&
          Era::commanderState(lead,c) && c.experience == 17,
          "A rejected payment without spoils passes the original award to the next listener");

    Headless::replace(Era::showCommander,takeLesson);
    Headless::expectedReport = "commander_drill onCommanderProgress: Commander changed during promotion";
    Era::commanderXP(lead,777,true);
    check(Headless::expectedReport.empty() && promotions == 1 && Era::commanderState(lead,c) &&
          c.experience == 1000 && !c.level && !c.skills[4] && c.stones[0] == 1,
          "Keep the credited award and the new stone when the open lesson becomes stale");

    c.stones[0] = 2;
    Era::saveCommander(lead->id,c);
    Headless::expectedReport = invalid;
    Era::commanderXP(lead,0,true);
    check(Headless::expectedReport.empty() && promotions == 2 && Era::commanderState(lead,c) &&
          !c.level && !c.skills[0] && !c.skills[4] && c.experience == 1000,
          "An answer cannot swap the selected skill or open a second listener's dialog");

    c.stones[0] = 1;
    Era::saveCommander(lead->id,c);
    Era::commanderXP(lead,0,true);
    check(promotions == 3 && Era::commanderState(lead,c) && c.level == 1 && c.skills[4] == 1 &&
          c.resistanceRank == 1 && c.experience == 1000,
          "Resume a pending promotion without repeating the original award");
    Headless::expectedReport = invalid;
    Era::commanderXP(lead,1000,true);
    check(Headless::expectedReport.empty() && promotions == 4 && Era::commanderState(lead,c) &&
          c.level == 2 && c.skills[0] == 1 && c.skills[4] == 1 && c.experience == 2000,
          "A malformed offer falls through before any lesson is displayed");

    Era::setCareerValue(lead->id,Era::CommanderPath,14);
    bool (*show)(int, Era::WindowState&, Era::WindowDriver*) = Era::showWindow;
    Headless::replace(show,buyLesson);
    check(Era::studySpell(lead,false), "Open the Commander spell page with a competing listener");

    TestBattle context;
    combatManager& battle = *context.battle;
    battle.Heroes[0] = lead;
    battle.currControl = battle.currArmyGroup = COMBAT_ATTACKER;
    battle.currArmyIndex = 0;
    battle.OnAntiMagicGarrison = false;
    Era::commanderState(lead,c);
    c.equipment[0] = 149;
    c.battles[0] = 7;
    Era::saveCommander(lead->id,c);
    Era::beginHits();
    Era::beginCommanders();
    battle.Armies[0][0].Init(eCreaturePikeman,3,lead,COMBAT_ATTACKER,0,86,0);
    battle.numArmies[0] += Era::putCommander(battle,0,1,false);
    if (battle.numArmies[0] != 2) {
        check(false,"Deploy the protected Commander");
        return;
    }
    battle.Armies[0][1].numTroops = 0;
    Headless::expectedReport = "commander_drill onBattleResult: invalid battle result or unavailable replay";
    recordCommanders(battle).settleCommanders();
    check(Headless::expectedReport.empty() && Era::commanderState(lead,c) &&
          c.status == 1 && !c.spoils && c.battles[0] == 7,
          "Armor protects a fallen Commander but no listener can invent survival or gear progress");
}

// The same pre-cast health arithmetic is used for Cure and the Soul Eater.

static void healing()
{
    army stack;
    stack.sMonInfo.hitPoints = 10;
    stack.origNumTroops = 5;
    const struct { int wounds, grant, alive, missing; } cases[] = {
        {3,  2, 3, 1}, {3,  3, 3, 0}, {3,  4, 4, 9},
        {3, 10, 4, 3}, {3, 13, 4, 0}, {3, 23, 5, 0},
        {0, 10, 4, 0}, {0, 11, 5, 9}, {0, 99, 5, 0}
    };
    for (int i = 0; i < int(sizeof(cases)/sizeof(cases[0])); ++i) {
        Era::nourish(stack,3,cases[i].wounds,cases[i].grant);
        check(stack.numTroops == cases[i].alive && stack.residualDamage == cases[i].missing,
              "Healing never adds a creature with no health");
    }
    stack.origNumTroops = INT_MAX;
    Era::nourish(stack,INT_MAX-1,3,INT_MAX);
    check(stack.numTroops == INT_MAX && !stack.residualDamage, "A large heal stops at original strength");
}

static void gates()
{
    hero* holder = gpGame->GetHero(eHeroGier);
    holder->initialize(eHeroGier);
    gpGame->townPool.resize(3);
    for (int i = 0; i < 3; ++i) {
        gpGame->townPool[i].id = i;
        Era::store(Era::TownGate,i*4+1,1);
        Era::store(Era::TownGate,i*4+2,holder->id);
    }
    for (int j = 0; j < HERO_BACKPACK_CAPACITY-1; ++j)
        holder->add_to_backpack(type_artifact(eArtifactCentaursAxe),-1);
    Era::store(Era::TownGate,9,4);
    Era::gateDay();
    check(!Era::read(Era::TownGate,1) && Era::read(Era::TownGate,5)==1 && Era::read(Era::TownGate,9)==3 &&
          holder->get_backpack(HERO_BACKPACK_CAPACITY-1).type==eArtifactGateKey,
          "A key in the last slot leaves later towns ticking and a second key pending");
    holder->clearBackpackSlot(0);
    Era::gateDay();
    check(!Era::read(Era::TownGate,5) && Era::read(Era::TownGate,9)==2 &&
          holder->get_backpack(0).type==eArtifactGateKey,
          "A pending Gate Key returns as soon as the hero has room");
    gpGame->townPool.clear();
}

static bool stonePicture(const char*,const char* name,bool sprite)
{
    return sprite && !strcmp(name,"Dlg_NPC2.def");
}

static void changePatient(TNormalDialogInfo info)
{
    hero* lead = gpGame->GetHero(eHeroGier);
    Era::Commander officer = {0};
    if (Era::commanderState(lead,officer)) {
        officer.faction = eTownCastle;
        Era::saveCommander(lead->id,officer);
    }
    Headless::onDialog(info);
}

static void visits()
{
    hero* lead=gpGame->GetHero(eHeroGier);
    lead->playerOwner=0;
    Era::Commander officer={0};
    if (!Era::commanderState(lead,officer)) {
        check(false,"The visiting hero has a Commander");
        return;
    }
    bool (*resource)(const char*,const char*,bool)=Era::havePicture;
    Headless::replace(resource,stonePicture);
    Headless::silence();
    const int frames[]={25,1,7,31};
    for (int i=0; i<4; ++i) {
        NewmapCell stone;
        stone.objectIndex = 7+i;
        stone.extraInfo = 0;
        const int before = officer.stones[i];
        check(stoneEncounter(*lead,stone,true) == StoneTaken && stone.objectIndex == 7+i &&
              Era::commanderState(lead,officer) && officer.stones[i] == before + (i == 1 || i == 2 ? 2 : 1) &&
              Headless::firstIcon.resource==RES_COMMANDER_SKILL && Headless::firstIcon.qualifier==frames[i],
              "Each Power Stone offers its plain first-rank skill frame");
    }
    officer.status=2;
    officer.faction=eTownDungeon;
    Era::saveCommander(lead->id,officer);
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    i32* resources = gpGame->player[0].resources;
    const int wealth = resources[CRYSTAL]+resources[GEMS];
    sanctuaryEncounter(*lead,true);
    check(resources[CRYSTAL]+resources[GEMS] == wealth && Headless::firstIcon.resource==RES_MONSTER &&
          Headless::firstIcon.qualifier==eCreatureCommanderAttacker+eTownDungeon &&
          Era::commanderState(lead,officer) && officer.status==2,
          "The Sanctuary refusal shows the fallen Commander and leaves it dead");
    void (*dialog)(TNormalDialogInfo) = DoNormalDialog;
    Headless::replace(dialog,changePatient);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::expectedReport = "wog_commander_sanctuary onAdventureUse: Commander or site changed before the grant";
    sanctuaryEncounter(*lead,true);
    Headless::replace(dialog,Headless::onDialog);
    check(Headless::expectedReport.empty() && resources[CRYSTAL]+resources[GEMS] == wealth &&
          Era::commanderState(lead,officer) && officer.status == 2 && officer.faction == eTownCastle,
          "The Sanctuary cannot charge for a Commander replaced during its question");
    officer.faction = eTownDungeon;
    Era::saveCommander(lead->id,officer);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    sanctuaryEncounter(*lead,true);
    check(resources[CRYSTAL]+resources[GEMS] == wealth-2 && Headless::firstIcon.resource==RES_MONSTER &&
          Headless::firstIcon.qualifier==eCreatureCommanderAttacker+eTownDungeon &&
          Era::commanderState(lead,officer) && officer.status==1,
          "The Sanctuary revival shows that same Commander");
    resources[CRYSTAL] = resources[GEMS] = 1;
    officer.status = 2;
    Era::saveCommander(lead->id,officer);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    sanctuaryEncounter(*lead,true);
    check(resources[CRYSTAL] == 1 && resources[GEMS] == 1 &&
          Era::commanderState(lead,officer) && officer.status == 1,
          "The Sanctuary waives the fee when the hero cannot pay two crystals or gems");
}

static std::string ability;
static bool readTable(int kind, Era::WindowState&, Era::WindowDriver* driver)
{
    if (!driver || kind!=Era::WindowKindBonusTable)
        return false;
    Era::Window e={0};
    static Era::WindowResult r;
    memset(&r,0,sizeof(r));
    e.window=kind;
    e.action=Era::WindowActionOpen;
    driver->answer(e,r);
    ability.erase();
    for (int i=0; i<r.count; ++i)
        if (r.changes[i].item==10 && r.changes[i].op==Era::WindowChangeText)
            ability=r.changes[i].text;
    return true;
}

static void lessons()
{
    Era::HeroLevel e = {0};
    Era::HeroLevelResult r = {0};
    e.hero = e.leader.hero = eHeroGem;
    e.phase = Era::HeroLevelPhaseLessons;
    e.owned = e.career = true;
    e.level = 20;
    e.officer.status = 1;
    e.leader.commander = 4;
    e.leader.kills = 30;
    r.action = Era::HeroLevelActionTrain;
    r.officer.train = true;
    r.officer.path = 22;
    r.officer.kills = 36;
    check(Era::checkOfficer(e,r), "A computer Commander can promote and earn up to six credits together");
    r.officer.kills = 37;
    check(!Era::checkOfficer(e,r), "An oversized lesson cannot be applied with a valid machine upgrade");
    r.officer.kills = 31;
    r.officer.path = 20;
    check(!Era::checkOfficer(e,r), "A computer cannot train in a missing class");
    r.officer.path = 22;
    e.human = true;
    check(!Era::checkOfficer(e,r), "A computer lesson cannot replace a human's chosen class");
    e.human = false;
    e.officer.status = 0;
    check(!Era::checkOfficer(e,r), "A stale lesson cannot recruit a missing Commander");
}

static void bonus()
{
    lessons();
    Era::CommanderTexts texts(false);
    Era::CommanderGearText gear = {230,2,3,7};
    const std::string pendant = texts.gear(gear);
    check(pendant.find("+15% Commander spell effectiveness") != std::string::npos &&
          pendant.find("1% for every 2") != std::string::npos,
          "The Pendant retains its literal percent and the following word");
    gear.row = 244;
    const std::string bow = texts.gear(gear);
    check(bow.find("after 2 victorious battles") != std::string::npos &&
          bow.find("10% chance to cripple the target") != std::string::npos,
          "The Bow shows both the remaining victories and the full chance to cripple");
    gear.row = 249;
    check(texts.gear(gear).find("10% chance to cripple the target") != std::string::npos,
          "The fully trained Bow still shows one percent sign");
    bool (*show)(int, Era::WindowState&, Era::WindowDriver*)=Era::showWindow;
    Headless::replace(show,readTable);
    TestBattle context;
    combatManager& b=*context.battle;
    b.EventCell=NULL;
    b.mainWindow=NULL;
    b.OnAntiMagicGarrison=false;
    b.currControl=b.currArmyGroup=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    Era::beginHits();
    Era::beginCommanders();
    for (int i=0; i<2; ++i) {
        hero* h=gpGame->GetHero(i ? eHeroSorsha : eHeroGier);
        h->playerOwner=i;
        b.Heroes[i]=h;
        b.iPlayer[i]=i;
        Era::setCareerValue(h->id,Era::CommanderPath,27);
        b.Armies[i][0].Init(eCreaturePikeman,3,h,ECombatSide(i),0,i ? 100 : 86,0);
        b.numArmies[i]+=Era::putCommander(b,i,1,false);
        if (b.numArmies[i]!=2) {
            check(false,"Deploy a Lancer on each side");
            return;
        }
    }
    for (int side=0; side<2; ++side) {
        b.currControl=b.currArmyGroup=ECombatSide(side);
        b.currArmyIndex=1;
        army& captain=b.Armies[side][1];
        Era::beginAction(b,&captain,COMBAT_ACTION_ARMY_MOVE,captain.gridIndex+(side ? -5 : 3));
        Era::closeAction(b);
    }
    SRand(14196);
    const int next=GameRand();
    SRand(14196);
    check(Era::bonusTable(b,combatManager::LEFT_GENERAL_GRIDINDEX) && strstr(ability.c_str(),"+{3%}"),
          "The attacking Lancer's bonus table shows its own three steps");
    check(Era::bonusTable(b,combatManager::LEFT_GENERAL_GRIDINDEX+1) && strstr(ability.c_str(),"+{5%}"),
          "The defending Lancer's bonus table shows its own five steps");
    check(GameRand()==next,"Opening the bonus tables does not spend the next game roll");
    Era::BattleOutcome result = recordCommanders(b);
    Era::Commander survivor = {0}, changed = {0};
    b.Heroes[1]->playerOwner = 2;
    result.settleCommanders();
    check(Era::commanderState(b.Heroes[0],survivor) && survivor.spoils &&
          Era::commanderState(b.Heroes[1],changed) && !changed.spoils,
          "The same Commander earns spoils but a new employer cannot inherit the battle");
    b.Heroes[1]->playerOwner = 1;
    survivor.spoils = false;
    Era::saveCommander(b.Heroes[0]->id,survivor);
    result.settleCommanders();
    check(Era::commanderState(b.Heroes[0],survivor) && !survivor.spoils &&
          Era::commanderState(b.Heroes[1],changed) && !changed.spoils,
          "A settled result cannot be claimed again by either side");
}

static void dragonheart()
{
    TestBattle context;
    combatManager& b = *context.battle;
    b.EventCell = NULL;
    b.mainWindow = NULL;
    b.OnAntiMagicGarrison = false;
    b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
    b.currArmyIndex = 0;
    b.SummonedElemental[0] = eCreatureWaterElemental;
    hero holder;
    holder.initialize(eHeroGem);
    holder.playerOwner = 0;
    holder.Level = 10;
    b.Heroes[0] = &holder;
    army& dragon = b.Armies[0][0];
    dragon.Init(eCreatureGreenDragon,1,&holder,COMBAT_ATTACKER,0,87,0);
    b.Armies[1][0].Init(eCreaturePikeman,3,NULL,COMBAT_DEFENDER,0,97,0);
    dragon.spellInfluence[eSpellSorrow] = 2;
    dragon.sorrowPenalty = 2;
    dragon.SetMorale(&holder,NULL,NULL,NULL,NULL,MAGIC_TERRAIN_INVALID,false);
    check(dragon.GetMorale(false)==-2,"Sorrow still affects a dragon without Dragonheart");
    holder.setPlace(eArtifactSlotMisc1,type_artifact(eArtifactDragonheart));
    dragon.SetMorale(&holder,NULL,NULL,NULL,NULL,MAGIC_TERRAIN_INVALID,false);
    check(dragon.GetMorale(false)==1,"Dragonheart keeps living dragons at positive morale");
    dragon.SetMorale(&holder,NULL,NULL,NULL,NULL,MAGIC_TERRAIN_CURSED_GROUND,false);
    check(!dragon.GetMorale(false),"Cursed Ground still suppresses morale");
    holder.setPlace(eArtifactSlotMisc2,type_artifact(eArtifactSpiritOfOppression));
    dragon.SetMorale(&holder,NULL,NULL,NULL,NULL,MAGIC_TERRAIN_INVALID,false);
    check(!dragon.GetMorale(false),"The Spirit of Oppression suppresses Dragonheart's good morale");
    holder.clearArtifactSlot(eArtifactSlotMisc2);

    b.m_magicTerrain = MAGIC_TERRAIN_MAGIC_PLAINS;
    // TestBattle starts with no adjacent hexes. A Faerie Dragon needs two.
    SRand(14196);
    Era::dragonheart(b,&holder);
    check(b.numArmies[0]==1 && b.SummonedElemental[0]==eCreatureWaterElemental && !Era::dragonCount(),
          "Dragonheart leaves the school intact when no two hexes are free");
    b.gAdjacentIndex[19][COMBAT_DIRECTION_WEST] = 18;
    b.gAdjacentIndex[18][COMBAT_DIRECTION_EAST] = 19;
    SRand(14196);
    Era::dragonheart(b,&holder);
    const int health = akCreatureTypeTraits[eCreatureFaerieDragon].hitPoints;
    check(b.numArmies[0]==2 && b.Armies[0][1].armyType==eCreatureFaerieDragon &&
          b.Armies[0][1].numTroops==max(1,1000/health) && b.SummonedElemental[0]==eCreatureWaterElemental &&
          !Era::dragonCount(),"Magic Plains grant Faerie Dragons without replacing the hero's elemental school");
    army& other = b.Armies[0][2];
    other.Init(eCreatureBoneDragon,1,&holder,COMBAT_ATTACKER,2,91,1);
    other.SetMorale(&holder,NULL,NULL,NULL,NULL,MAGIC_TERRAIN_INVALID,false);
    check(!other.GetMorale(false),"An undead dragon remains immune to morale");
    other.Init(eCreaturePikeman,1,&holder,COMBAT_ATTACKER,2,91,1);
    other.SetMorale(&holder,NULL,NULL,NULL,NULL,MAGIC_TERRAIN_INVALID,false);
    check(!other.GetMorale(false),"Dragonheart does not raise an ordinary Pikeman's morale");
}

static Era::CommanderReply readSheet(const Era::CommanderView& view, int& number)
{
    const Era::CommanderStatsResult& s = *view.stats;
    check(s.high > 0 && s.low == s.high, "The sheet shows maximum damage at both ends of the range");
    if (view.who) {
        const int attack = Era::archRepairs() ? 0 : 99;
        const int defense = Era::archRepairs() ? 249 : 97;
        check(s.share == 50 && view.modifiedPrimary(ePriSkillAttack) == s.attack + attack + attack/2 &&
              view.modifiedPrimary(ePriSkillDefense) == s.defense + defense + defense/2,
              "The Shaman shares only the Attack and Defense that count in battle");
    } else {
        std::string name, biography;
        view.identity(name, biography, "Guardian class");
        check(name == GetArmyName(TCreatureType(eCreatureCommanderDefender+eTownRampart), CREATURE_NAME_SINGULAR) &&
              biography == "Guardian class" && view.modifiedPrimary(ePriSkillAttack) == s.attack,
              "The bank guard shows its class and creature name without any hero biography or bonus");
    }
    number = -1;
    return Era::CommanderClosed;
}

static void sheet()
{
    hero* lead = gpGame->GetHero(eHeroGier);
    lead->playerOwner = 0;
    Era::Commander c = {0};
    if (!Era::commanderState(lead,c)) {
        check(false, "Read the Commander before opening his sheet");
        return;
    }
    bool take = true;
    for (int faction = 0; faction < kNumTownTypes; ++faction) {
        c.faction = faction;
        for (int item = 146; item <= 155; ++item) {
            Era::saveCommander(lead->id,c);
            if (!Era::giveCommander(lead,item))
                take = false;
        }
    }
    check(take, "Each Commander class accepts all ten Commander artifacts");
    c.faction = eTownFortress;
    c.abilities = 4;
    Era::saveCommander(lead->id,c);
    lead->SetPrimarySkill(ePriSkillAttack, Era::archRepairs() ? 250 : 100);
    lead->SetPrimarySkill(ePriSkillDefense, Era::archRepairs() ? 249 : 97);
    Headless::replace(Era::showCommander,readSheet);
    check(Era::commanderSheet(lead), "Inspect the hero's Shaman");
    TestBattle context;
    combatManager& b = *context.battle;
    army& guard = b.Armies[1][0];
    Era::beginCommanders();
    guard.Init(TCreatureType(eCreatureCommanderDefender+eTownRampart),1,NULL,COMBAT_DEFENDER,0,97,-1);
    guard.sMonInfo.damageHighBound = 51;
    Era::guardOfficer(guard,4,eSpellShield,2,5);
    check(guard.sMonInfo.damageLowBound == 51 && Era::commanderSheet(guard),
          "Inspect the defending bank officer with Maximum Damage Always");
    recordCommanders(b);
}

static void deployment()
{
    TestBattle match;
    combatManager& b = *match.battle;
    hero* lead = gpGame->GetHero(eHeroGier);
    lead->playerOwner = 0;
    b.Heroes[0] = lead;
    b.currControl = b.currArmyGroup = COMBAT_ATTACKER;
    b.currArmyIndex = 1;
    b.OnAntiMagicGarrison = false;
    b.Armies[0][0].Init(eCreaturePikeman,3,lead,COMBAT_ATTACKER,0,86,0);
    army& target = b.Armies[1][0];
    target.Init(eCreaturePikeman,20,NULL,COMBAT_DEFENDER,0,97,0);
    const TCreatureTypeTraits base = akCreatureTypeTraits[eCreatureCommanderAttacker];
    Era::Commander officer = {0};
    if (!Era::commanderState(lead,officer)) {
        check(false, "The Castle hero starts with a Commander");
        return;
    }
    officer.level = 4;
    officer.abilities = (1<<4) | (1<<10) | (1<<12);
    officer.equipment[0] = 155;
    Era::saveCommander(lead->id,officer);
    Era::beginCommanders();
    b.numArmies[0] += Era::putCommander(b,0,1,false);
    army& captain = b.Armies[0][1];
    if (b.numArmies[0]!=2 || !Era::commanderHasRecord(captain)) {
        check(false, "Deploy the level five Paladin");
        return;
    }
    army& ally = b.Armies[0][0];
    ally.clear_AI_values();
    target.clear_AI_values();
    captain.clear_AI_values();
    ally.set_AI_expected_damage(0);
    target.set_AI_expected_damage(0);
    captain.set_AI_expected_damage(0);
    type_AI_spellcaster ai(NULL,&b,b.currControl,true);
    i32 score = 0;
    check(ai.chooseCommanderTarget(captain,score)<0 && score==0,
          "A healthy army gives the Paladin no reason to spend Cure");
    ally.residualDamage = 7;
    check(ai.chooseCommanderTarget(captain,score)==ally.gridIndex && score>0,
          "The Paladin values the wounded ally even when it is a smaller stack");
    check(ai.chooseCommanderTarget(captain,score)<0 && captain.sMonInfo.m_numSpells==2,
          "A spell must improve on the available attack and scoring costs no charges");
    ally.residualDamage = 0;
    score = 0;
    Era::commanderSpellChange(captain,eSpellMagicBolt);
    check(ai.chooseCommanderTarget(captain,score)==target.gridIndex && score>0,
          "A damaging Commander spell targets the enemy");
    Era::commanderSpellChange(captain,eSpellCure);
    hero* defender = gpGame->GetHero(eHeroSorsha);
    defender->playerOwner = 5;
    b.Heroes[1] = defender;
    b.iPlayer[1] = 5;
    Era::saveCommander(defender->id,officer);
    b.numArmies[1] += Era::putCommander(b,1,1,false);
    army& defenders = b.Armies[1][1];
    target.sMonInfo.attributes |= creatureDone;
    const int troops = target.numTroops * target.sMonInfo.baseFightValue;
    const int defending = troops + Era::commanderWorth(defender);
    const int attacking = b.retreatValue(COMBAT_ATTACKER);
    check(defending>troops && b.retreatValue(COMBAT_DEFENDER)==defending,
          "The retreat decision counts the defender's Commander once");
    town siege;
    b.combatTown = &siege;
    check(b.retreatValue(COMBAT_DEFENDER)==int(defending*1.1) &&
          b.retreatValue(COMBAT_ATTACKER)==attacking,
          "Siege protection scales the whole defending army, including its Commander");
    defenders.numTroops = 0;
    check(b.retreatValue(COMBAT_DEFENDER)==int(troops*1.1),
          "A defeated Commander no longer contributes to a siege estimate");
    b.combatTown = NULL;
    const TCreatureTypeTraits& retained = akCreatureTypeTraits[eCreatureCommanderAttacker];
    check(captain.origHitPoints!=base.hitPoints && captain.Is(creatureShootingArmy) &&
          retained.hitPoints==base.hitPoints && retained.special_ability==base.special_ability &&
          retained.attributes==base.attributes && retained.m_numSpells==base.m_numSpells,
          "The deployed Commander does not rewrite global stats, hints or attacks");

    SRand(14196);
    Random(1,100);
    const int next = GameRand();
    SRand(14196);
    const bool success = Era::commanderParalyzes(&captain);
    check(success && !Era::commanderStare(&captain,&target,success) && GameRand()==next,
          "Paralysis consumes this hit's secondary effect without an extra Gorgon roll");
    SRand(13047);
    const bool failed = Era::commanderParalyzes(&captain);
    check(!failed && Era::commanderStare(&captain,&target,failed)==5,
          "A failed paralysis roll still allows the Commander's normal stare");

    check(captain.sMonInfo.m_numSpells==2 && captain.sMonInfo.special_ability &&
          strstr(captain.sMonInfo.special_ability,"Cure (2)"),
          "A Commander with the ring shows both available charges");
    Era::commanderSpellChange(captain,eSpellBless);
    captain.cast_spell(captain.gridIndex);
    check(captain.sMonInfo.m_numSpells==1 && strstr(captain.sMonInfo.special_ability,"Cure (1)"),
          "The first cast leaves one charge in the Commander hint");
    Era::commanderSpellChange(captain,eSpellTailWind);
    captain.cast_spell(captain.gridIndex);
    check(!captain.sMonInfo.m_numSpells && Era::commanderSpell(captain)<0 &&
          strstr(captain.sMonInfo.special_ability,"Cure (0)"),
          "The last cast leaves zero charges and closes the spell action");

    captain.numTroops = 0;
    captain.sMonInfo.attributes |= creatureDead;
    Era::BattleOutcome lost = recordCommanders(b);
    check(b.ExperienceValueOfStack(0)==500+captain.origHitPoints,
          "A defeated Commander grants its own deployed health even after battle cleanup");
    lost.settleCommanders();
    army& guard = b.Armies[1][1];
    guard.Init(eCreatureCommanderAttacker,3,NULL,COMBAT_DEFENDER,1,100,1);
    check(guard.origHitPoints==base.hitPoints && guard.sMonInfo.special_ability==base.special_ability &&
          guard.sMonInfo.m_numSpells==base.m_numSpells && !Era::commanderHasRecord(guard),
          "An ordinary Commander creature inherits no previous hero's training");
}

} // namespace FixCommanders
