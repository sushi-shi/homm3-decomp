// Run the same script order and settings as the launcher's WoG preset.
#include "wog_preset.h"
#include "advmgr.h"
#include "text.h"
#include "era_creatures.h"
#include "../encounter.h"

static void checkWoGCounterSpells()
{
    // One seed per possible percent roll also covers both sides of each
    // comparison and the no-draw path when Eagle Eye is absent.
    int seeds[100]={0};
    int missing=100;
    for (int seed=1; missing && seed<10000; ++seed) {
        SRand(seed);
        int roll=SRandom(0,99);
        if (!seeds[roll]) {
            seeds[roll]=seed;
            --missing;
        }
    }
    check(!missing,"Reach every counterspell roll with the native generator");
    const TArtifact items[]={eArtifactBirdOfPerception,eArtifactStoicWatchman,eArtifactEmblemOfCognizance};
    for (int i=0; i<sizeof(Recorded::counter)/sizeof(Recorded::counter[0]); ++i) {
        const Recorded::Counter& row=Recorded::counter[i];
        hero own;
        own.initialize(eHeroSolmyr);
        own.SSLevel[eSecSkillEagleEye]=row.rank;
        bool valid=true;
        for (int item=0; item<3; ++item)
            if ((row.artifacts&(1<<item)) && !own.equip_artifact(items[item],eArtifactSlotAny))
                valid=false;
        for (int draw=0; draw<100; ++draw) {
            SRand(seeds[draw]);
            if (row.rank)
                SRandom(0,99);
            int next=SRandom(0,32767);
            SRand(seeds[draw]);
            if (Era::counterSpell(&own)!=(draw<row.chance) || SRandom(0,32767)!=next)
                valid=false;
        }
        referenceCheck(valid,row.line,"Counterspell chance and next draw for a set of Eagle Eye artifacts");
    }
}

static void checkWoGFirstAid()
{
    // FieldSkills takes the strength draw first. Keep the following slot
    // draw live so the search has to wrap around the army.
    int seeds[51]={0};
    int missing=50;
    for (int seed=1; missing && seed<10000; ++seed) {
        SRand(seed);
        int roll=Random(1,50);
        if (!seeds[roll]) {
            seeds[roll]=seed;
            --missing;
        }
    }
    check(!missing,"Reach every first aid strength with the native generator");
    hero medics[2];
    for (int cart=0; cart<2; ++cart) {
        hero& h=medics[cart];
        h.initialize(eHeroSolmyr);
        h.playerOwner=0;
        check(h.equip_artifact(eArtifactFirstAidTent,eArtifactSlotWarMachine3),"Equip First Aid Tent");
        if (cart)
            check(h.equip_artifact(eArtifactAmmoCart,eArtifactSlotWarMachine2),"Equip Ammo Cart");
    }
    for (int i=0; i<sizeof(Recorded::aid)/sizeof(Recorded::aid[0]); ++i) {
        const Recorded::Aid& row=Recorded::aid[i];
        if (!Era::unitAvailable(row.unit))
            continue;
        hero& h=medics[row.ammo];
        h.Level=row.level;
        h.SSLevel[eSecSkillFirstAid]=row.rank;
        int slot=row.unit%7;
        armyGroup& group=h.heroArmy;
        group.Initialize();
        group.Add(TCreatureType(row.unit),1+row.losses,slot);
        Era::FieldSkills field;
        bool left=i%2==0;
        field.begin(left ? &h : NULL,left ? NULL : &h,left ? &group : NULL,left ? NULL : &group);
        group.numTroops[slot]=1;
        SRand(seeds[row.roll]);
        Random(1,50);
        Random(0,6);
        int next=Random(0,32767);
        SRand(seeds[row.roll]);
        field.finish(left ? COMBAT_WINNER_LEFT : COMBAT_WINNER_RIGHT);
        referenceCheck(akCreatureTypeTraits[row.unit].hitPoints==row.health &&
                       group.numTroops[slot]==1+row.revived && Random(0,32767)==next,
                       row.line,"First Aid restores casualties and consumes only its two rolls");
    }
}

static void checkWoGSkills()
{
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner=5;
    own.SSLevel[eSecSkillEagleEye]=0;
    int rank;
    for (rank=0; rank<=3; ++rank) {
        own.SSLevel[eSecSkillLearning]=rank;
        bool training=true;
        for (int seed=0; seed<100; ++seed) {
            int stat;
            for (stat=0; stat<4; ++stat)
                own.SetPrimarySkill(stat,seed%2 ? 99 : 1);
            SRand(seed);
            int roll=rank ? Random(1,100) : 0;
            int statId=rank ? Random(0,3) : -1;
            int next=Random(0,32767);
            SRand(seed);
            Era::trainHero(&own,false);
            for (stat=0; stat<4; ++stat) {
                int expected=seed%2 ? 99 : 1+(stat==statId && roll<=5+15*rank);
                if (own.GetStoredPrimarySkill(stat)!=expected)
                    training=false;
            }
            if (Random(0,32767)!=next)
                training=false;
        }
        check(training,"Learning increases only the rolled stat below 99 and preserves the next draw");
    }
    bool disabled[kNumSpells];
    memcpy(disabled,gpGame->m_spellDisabledInfo,sizeof(disabled));
    memset(gpGame->m_spellDisabledInfo,true,sizeof(disabled));
    own.clear_spellbook();
    if (!own.IsWieldingArtifact(eArtifactSpellbook))
        check(own.equip_artifact(eArtifactSpellbook,eArtifactSlotSpellbook),"Equip Scholar spellbook");
// Only the recorded candidate is available. The draw must pass even
    // at Basic Scholar so this checks eligibility independently of chance.
    int seedForLesson=1;
    for (; seedForLesson<100; ++seedForLesson) {
        SRand(seedForLesson);
        if (Era::roll16()%100>=60)
            break;
    }
    check(seedForLesson<100,"Reach a successful weekly Scholar roll");
    for (int i=0; i<sizeof(Recorded::study)/sizeof(Recorded::study[0]); ++i) {
        const Recorded::Study& row=Recorded::study[i];
        SpellID spell=SpellID(row.spell);
        own.clear_spellbook();
        own.SetSpellAccess(spell,row.known!=0,row.known!=0);
        own.SSLevel[eSecSkillMagicScholar]=row.scholar;
        own.SSLevel[eSecSkillWisdom]=row.wisdom;
        gpGame->m_spellDisabledInfo[spell]=row.banned!=0;
        SRand(seedForLesson);
        Era::teachSpell(&own,true,false);
        referenceCheck(akSpellTraits[spell].m_level==row.level &&
                       own.is_in_spellbook(spell)==(row.known || row.eligible),
                       row.line,"Weekly Scholar respects rank, Wisdom, learned spells and map bans");
        gpGame->m_spellDisabledInfo[spell]=true;
    }
    memcpy(gpGame->m_spellDisabledInfo,disabled,sizeof(disabled));

    int player=giCurPlayer;
    giCurPlayer=5;
    own.mapX=6; own.mapY=6; own.mapZ=0;
    own.SSLevel[eSecSkillScouting]=eMasteryExpert;
    own.flags=0;
    own.mana=32760;
    own.currMobility=800;
    // The VC6 draws are 1201 and 9, respectively.
    SRand(356);
    Era::scoutStep(&own);
    check(own.mana==32767,"Scouting mana gain saturates at the hero field limit");
    SRand(726);
    Era::scoutStep(&own);
    check(own.currMobility==1200,"Scouting grants 400 movement on a free land tile");
    own.flags|=hero::HERO_FLAG_IN_BOAT;
    SRand(726);
    int next=Random(0,2399);
    SRand(726);
    Era::scoutStep(&own);
    check(own.currMobility==1200 && Random(0,2399)==next,"Scouting skips boat movement without a draw");
    giCurPlayer=player;
}

static void checkWoGCompanions()
{
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner=0;
    int month=gpGame->month, week=gpGame->week, day=gpGame->day;
    int key=own.id*8;
    Era::resetHench(own.id);
    for (int i=0; i<sizeof(Recorded::companion)/sizeof(Recorded::companion[0]); ++i) {
        const Recorded::Companion& row=Recorded::companion[i];
        if (row.unit>=kNumCreatureTypes && !Era::unitAvailable(row.unit))
            continue;
        gpGame->month=(row.day-1)/28+1;
        gpGame->week=(row.day-1)/7%4+1;
        gpGame->day=(row.day-1)%7+1;
        own.Level=row.heroLevel;
        Era::store(Era::HenchState,key,row.unit+1);
        Era::store(Era::HenchState,key+1,2);
        Era::store(Era::HenchState,key+2,row.earned);
        Era::HenchStatsResult r;
        const TCreatureTypeTraits& t=akCreatureTypeTraits[row.unit];
        referenceCheck(t.baseFightValue==row.fight && t.AI_value==row.ai &&
                       Era::henchStats(&own,r,true) && r.requirement==row.rate &&
                       r.experience==row.experience && r.level==row.level &&
                       r.attack==row.attack && r.defense==row.defense && r.low==row.low &&
                       r.high==row.high && r.health==row.health && r.speed==row.speed,
                       row.line,"Henchman progression and combat bonuses");
    }
    Era::resetHench(own.id);
    gpGame->month=month;
    gpGame->week=week;
    gpGame->day=day;
}

static void checkWoGWeeks()
{
    int saved[3];
    int i;
    for (i=0; i<3; ++i)
        saved[i]=Era::read(Era::WeekSchedule,i);
    Era::clearWeek();
    Era::store(Era::WeekSchedule,0,1); // Week of the Monster
    Era::store(Era::WeekSchedule,2,2); // a forecast already exists
    for (i=0; i<sizeof(Recorded::week)/sizeof(Recorded::week[0]); ++i) {
        const Recorded::Week& row=Recorded::week[i];
        if (!Era::unitAvailable(row.unit))
            continue;
        const TCreatureTypeTraits& t=akCreatureTypeTraits[row.unit];
        Era::store(Era::WeekSchedule,1,row.unit);
        Era::loadWeek();
        bool applied=Era::weekBonus(row.unit) && t.attackSkill==row.attack &&
            t.defenseSkill==row.defense && t.damageLowBound==row.low &&
            t.damageHighBound==row.high && t.hitPoints==row.health && t.speed==row.speed &&
            t.growthRate==row.growth && Era::refugee(-1)==(row.place ? row.unit : -1);
        Era::clearWeek();
        referenceCheck(applied && t.attackSkill==row.baseAttack && t.defenseSkill==row.baseDefense &&
                       t.damageLowBound==row.baseLow && t.damageHighBound==row.baseHigh &&
                       t.hitPoints==row.baseHealth && t.speed==row.baseSpeed && t.growthRate==row.baseGrowth,
                       row.line,"Monster week applies and reverts all bonuses");
    }
    for (i=0; i<3; ++i)
        Era::store(Era::WeekSchedule,i,saved[i]);
}

static void checkWoGScrollCasts()
{
    int i;
    for (i=0; i<sizeof(Recorded::scroll)/sizeof(Recorded::scroll[0]); ++i) {
        const Recorded::Scroll& row=Recorded::scroll[i];
        referenceCheck((Era::scrollHint(row.spell)!=NULL)==row.valid,row.line,"Living scroll eligibility");
    }
    Era::store(Era::ScriptSeed,0,23);
    for (i=0; i<sizeof(Recorded::earthquake)/sizeof(Recorded::earthquake[0]); ++i) {
        const Recorded::Earthquake& row=Recorded::earthquake[i];
        // Use the mixed set with four distinguishable effects. A spell with
        // no obstacle to remove must also leave every stack untouched.
        if (row.second!=eSpellCurse && row.spell!=eSpellRemoveObstacle)
            continue;
        hero own;
        own.initialize(THeroID(row.hero));
        own.playerOwner=0;
        int spells[]={row.first,row.second,row.third,row.fourth,row.fifth};
        bool equipped=true;
        int j;
        for (j=0; j<5; ++j) {
            TArtifactSlot slot=j==4 ? eArtifactSlotMisc5 : TArtifactSlot(eArtifactSlotMisc1+j);
            if (!own.equip_artifact(type_artifact(SpellID(spells[j])),slot))
                equipped=false;
        }
        CSprite portrait("caster",RType_combat_hero,64,96);
        TestBattle match;
        combatManager& b=*match.battle;
        b.Heroes[0]=&own;
        b.cmbtHero[0]=&portrait;
        b.turn_number=row.round+1;
        b.currControl=b.currArmyGroup=ECombatSide(row.actor/21);
        b.currArmyIndex=row.actor%21;
        b.combatTown=NULL;
        b.OnAntiMagicGarrison=false;
        b.iSideSpellPower[0]=3;
        int left=row.actor<21 ? row.actor : 0;
        int right=row.actor<21 ? 0 : row.actor-21;
        b.numArmies[0]=left+1;
        b.numArmies[1]=right+1;
        for (j=0; j<left; ++j)
            b.Armies[0][j].numTroops=0;
        for (j=0; j<right; ++j)
            b.Armies[1][j].numTroops=0;
        army& ally=b.Armies[0][left];
        army& enemy=b.Armies[1][right];
        ally.Init(eCreaturePikeman,50,&own,COMBAT_ATTACKER,left,87,1);
        enemy.Init(eCreaturePikeman,500,NULL,COMBAT_DEFENDER,right,97,4);
        int hp=enemy.get_total_hit_points(false);
        int mana=own.mana;
        Era::actionSetup(b,type_point(6,6,0));
        Era::advanceScrolls(b,NULL);
        Era::advanceScrolls(b,row.actor<21 ? &ally : &enemy);
        referenceCheck(equipped && own.mana==mana && b.currControl==row.actor/21 &&
                       (enemy.get_total_hit_points(false)<hp)==(row.spell==eSpellMagicBolt) &&
                       (enemy.get_spell_time(eSpellCurse)>0)==(row.spell==eSpellCurse) &&
                       (enemy.get_spell_time(eSpellWeakness)>0)==(row.spell==eSpellWeakness) &&
                       (enemy.get_spell_time(eSpellMuckAndMire)>0)==(row.spell==eSpellMuckAndMire),
                       row.line,"Living scroll spell actually cast");
        b.cmbtHero[0]=NULL;
    }
}

static void checkWoGCombat()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner=0;
    b.Heroes[0]=&own;
    // LoadIcons supplies a portrait even during quick combat. CastSpell
    // queries the animation length after applying a scroll.
    CSprite portrait("caster",RType_combat_hero,64,96);
    b.cmbtHero[0]=&portrait;
    b.turn_number=1;
    b.currControl=b.currArmyGroup=COMBAT_DEFENDER;
    b.currArmyIndex=0;
    b.combatTown=NULL;
    b.OnAntiMagicGarrison=false;
    b.iSideSpellPower[0]=3;
    army& ally=b.Armies[0][0];
    army& enemy=b.Armies[1][0];
    ally.Init(eCreaturePikeman,50,&own,COMBAT_ATTACKER,0,87,1);
    enemy.Init(eCreaturePikeman,500,NULL,COMBAT_DEFENDER,0,97,4);
    own.SSLevel[eSecSkillLuck]=eMasteryExpert;
    int attack=ally.sMonInfo.attackSkill;
    int defense=ally.sMonInfo.defenseSkill;
    SRand(8);
    Era::battleSkills(b);
    check(ally.sMonInfo.attackSkill==attack+2 && ally.sMonInfo.defenseSkill==defense+2 &&
          ally.get_spell_time(eSpellFortune)==100 && !enemy.get_spell_time(eSpellFortune),
          "Luck grants Fortune and two points of attack and defense to the chosen slot");
    Era::store(Era::ChestHex,own.id,12);
    Era::applyChestCurses(b);
    check(ally.get_spell_time(eSpellWeakness)==255 && ally.get_spell_time(eSpellMuckAndMire)==255 &&
          !ally.get_spell_time(eSpellDisease) && !enemy.get_spell_time(eSpellWeakness),
          "Chest curses select only the hero's troops and the stored effects");
    Era::store(Era::ChestHex,own.id,0);

    bool equipped=true;
    for (int i=0; i<5; ++i) {
        TArtifactSlot slot=i==4 ? eArtifactSlotMisc5 : TArtifactSlot(eArtifactSlotMisc1+i);
        if (!own.equip_artifact(type_artifact(eSpellMagicBolt),slot))
            equipped=false;
    }
    check(equipped,"Equip five living scrolls");
    type_point location(6,6,0);
    Era::store(Era::ScriptSeed,0,23);
    int mana=own.mana;
    int hp=enemy.get_total_hit_points(false);
    b.iPlayer[1]=5;
    Era::actionSetup(b,location);
    Era::advanceScrolls(b,NULL);
    Era::advanceScrolls(b,&ally);
    check(enemy.get_total_hit_points(false)==hp,"Living scrolls ignore opposing players");
    b.iPlayer[1]=-1;
    Era::actionSetup(b,location);
    Era::advanceScrolls(b,NULL);
    Era::advanceScrolls(b,&ally);
    check(enemy.get_total_hit_points(false)<hp && b.currControl==1 && own.mana==mana &&
          own.get_artifact(eArtifactSlotMisc1).type==eArtifactSpellScroll,
          "Five living scrolls guarantee a free spell against neutrals and restore control");
    hp=enemy.get_total_hit_points(false);
    Era::advanceScrolls(b,&enemy);
    check(enemy.get_total_hit_points(false)==hp,"Living scrolls cast at most once in a round");

    own.SetPrimarySkill(ePriSkillAttack,12);
    own.SSLevel[eSecSkillBattlefieldBallistics]=eMasteryExpert;
    check(own.equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1),"Equip a WoG Ballista");
    b.numArmies[0]=2;
    b.numArmies[1]=2;
    army& engine=b.Armies[0][1];
    engine.Init(eCreatureBallista,3,&own,COMBAT_ATTACKER,1,52,1);
    b.Armies[1][1].Init(eCreaturePikeman,1,NULL,COMBAT_DEFENDER,1,98,3);
    int shots=engine.sMonInfo.numShots;
    SRand(2306);
    Era::openingVolley(b);
    check(enemy.get_total_hit_points(false)<hp && b.Armies[1][1].numTroops==1,
          "Opening volley selects the stack with more removable fighting strength");
    b.cmbtHero[0]=NULL;
    check(engine.numTroops==3 && engine.sMonInfo.numShots==shots &&
          b.currControl==1 && b.currArmyGroup==1 && b.currArmyIndex==0 &&
          Era::volleyDamage(&engine,10)==10,"Opening volley restores the machine and current turn");
}

static void checkWoGDialogs()
{
    int player=gpGame->GetLocalPlayerGamePos();
    Era::RenameResult personal={{0}},city={{0}};
    check(Era::requestName(Era::HeroName,player,"Solmyr",personal) &&
          !strcmp(personal.title,"Rename hero Solmyr.") && personal.prompt[0] && !personal.hint[0],
          "Hero rename shows a local prompt without the town hint");
    char hint[80];
    check(Era::requestName(Era::TownName,player,"Highcastle",city) &&
          !strcmp(city.title,"Rename town Highcastle.") && city.prompt[0] &&
          Era::nameHint(Era::TownName,player,"Highcastle",hint) && !strcmp(hint,city.hint) &&
          strstr(hint,"rename this town"),"Town rename provides its own prompt and hint");
    char tooLong[65];
    memset(tooLong,'x',sizeof(tooLong)-1);
    tooLong[64]=0;
    check(!Era::nameHint(Era::TownName,(player+1)%8,"Rival",hint) &&
          !Era::requestName(Era::HeroName,player,tooLong,personal),
          "Foreign and oversized names never open the rename dialog");

    hero mage;
    mage.initialize(eHeroSolmyr);
    mage.playerOwner=player;
    mage.mana=15;
    mage.currMobility=500;
    mage.SSLevel[eSecSkillMysticism]=eMasteryBasic;
    Era::DivinationResult week={0},guild={0},foe={0};
    check(Era::prediction(&mage,2,"",0,-1,0,week) && !week.mana && !week.movement &&
          !Era::prediction(&mage,0,"Castle",1,eTownCastle,0,guild),
          "Basic Mysticism reveals the week but cannot inspect a guild");
    mage.SSLevel[eSecSkillMysticism]=eMasteryAdvanced;
    check(Era::prediction(&mage,0,"Castle",3,eTownCastle,0,guild) &&
          guild.mana==15 && guild.movement && strstr(guild.prompt,"Castle") &&
          mage.currMobility==500 && mage.mana==15,
          "Guild forecast quotes all remaining mana and movement before consent");
    Era::DivinationResult full={0};
    check(!Era::prediction(&mage,0,"Castle",4,eTownCastle,0,full),
          "Castle cannot forecast a fifth guild level");
    mage.SSLevel[eSecSkillMysticism]=eMasteryExpert;
    int edge=mage.GetVisibility()+1;
    check(!Era::prediction(&mage,1,"Enemy",0,-1,edge*edge,foe) &&
          Era::prediction(&mage,1,"Enemy",0,-1,edge*edge-1,foe) && foe.mana==5 && !foe.movement,
          "Expert inspection respects the strict visibility boundary");

    int index=gpGame->generatorPool.size();
    gpGame->generatorPool.resize(index+1);
    generator& home=gpGame->generatorPool[index];
    home.genClass=CREATURE_GENERATOR_1;
    home.genType=0;
    home.mapX=4; home.mapY=6; home.mapZ=0;
    home.Initialize(player);
    home.population[0]=27;
    NewmapCell tile;
    tile.type=CREATURE_GENERATOR_1;
    tile.is_trigger=true;
    tile.extraInfo=index;
    const char* name=gCreatureGenerator1Names[0];
    const char* color=gOwnedByColor[player];
    gCreatureGenerator1Names[0]="Guardhouse";
    gOwnedByColor[player]="Red";
    Era::DwellingStock stock;
    Era::DwellingHintResult popup={0};
    check(Era::dwellingStock(&tile,NULL,player,stock,popup) &&
          !strcmp(popup.notice,"{Guardhouse}\n\nRed") && stock.types[0]==RES_MONSTER &&
          stock.details[0]==((27<<16)|home.type[0]) && stock.types[1]==-1 && !stock.details[1],
          "Right click on an allied dwelling includes its title, owner and exact stock");
    mage.mapX=4; mage.mapY=6; mage.mapZ=0;
    check(!Era::dwellingHint(&tile,&mage,player),"Hero occupying a dwelling keeps the usual hero popup");
    tile.extraInfo=gpGame->generatorPool.size();
    check(!Era::dwellingHint(&tile,NULL,player),"Out-of-range dwelling IDs do not display a popup");
    gCreatureGenerator1Names[0]=name;
    gOwnedByColor[player]=color;
    home.set_owner(-1);
    gpGame->generatorPool.resize(index);
}

static void checkWoGVisits()
{
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner=0;
    own.numSSs=0;
    memset(own.SSOrder,0,sizeof(own.SSOrder));
    memset(own.SSLevel,0,sizeof(own.SSLevel));
    own.SetSS(eSecSkillLearning,eMasteryAdvanced);
    own.currMobility=500;
    long& gold=gpGame->player[0].resources[GOLD];
    long previous=gold;
    gold=1999;
    Era::Visit e={0};
    e.site=51;
    e.x=11; e.y=12;
    e.hero=own.id;
    e.human=1;
    e.week=e.day=1;
    e.choice=-1;
    Era::VisitResult menu={0},price={0},poor={0},deal={0};
    check(Era::visitStep(&own,e,menu) && menu.action==1 && menu.phase==1 &&
          menu.choices[0][0] && !menu.choices[1][0],"Market lists the hero's one skill");
    e.phase=menu.phase;
    e.choice=0;
    check(Era::visitStep(&own,e,price) && price.action==1 && price.phase==100+eSecSkillLearning &&
          strstr(price.prompt,"500 movement"),"Confirm the skill, gold and movement cost");
    e.phase=price.phase;
    check(Era::visitStep(&own,e,poor) && poor.skill==-1 && !poor.funds[GOLD] &&
          !poor.action && poor.movement==500 && strstr(poor.prompt,"2,000"),
          "Market rejects a purchase one gold short without consuming the skill");
    gold=2000;
    check(Era::visitStep(&own,e,deal) && deal.skill==eSecSkillLearning && !deal.rank &&
          Era::applyVisit(&own,e,deal) && !gold && !own.currMobility &&
          !own.SSLevel[eSecSkillLearning] && !own.numSSs,
          "Exact funds and movement pay for a complete skill removal");
    gold=previous;

    Era::VisitResult tower={0};
    e.site=9;
    e.phase=0;
    e.choice=-1;
    check(Era::visitStep(&own,e,tower) && tower.action==1 && tower.phase==1 &&
          !strcmp(tower.choices[0],"Attack") && !strcmp(tower.choices[3],"Knowledge"),
          "Arcane Tower offers four primary skills");
    e.site=57;
    e.x=13;
    e.roll[0]=1;
    e.roll[1]=65;
    e.roll[2]=63;
    Era::VisitResult create={0},enter={0},challenge={0};
    check(Era::visitStep(&own,e,create) && create.state[0]==2 && create.state[1]==1 &&
          create.state[2]==63 && Era::applyVisit(&own,e,create),"Store two cave branches on the map");
    check(Era::visitStep(&own,e,enter) && enter.action==1 && enter.phase==1 &&
          !strcmp(enter.choices[0],"Explore"),"Second cave read uses the existing branches");
    e.phase=enter.phase;
    e.choice=0;
    check(Era::visitStep(&own,e,challenge) && challenge.action==5 &&
          challenge.enemy==eCreatureInfernalTroglodyte && challenge.quantity==70 &&
          challenge.severity==1,"Choosing Explore opens the guarded cave encounter");
}

static void checkWoGCave()
{
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner=0;
    own.heroArmy.Initialize();
    own.heroArmy.Add(eCreaturePikeman,42,2);
    type_point location(10,9,0);
    NewmapCell stall;
    stall.type=SHRINE3;
    Era::CaveSale offer={0};
    Era::CaveSaleResult quote={0};
    check(!Era::caveOffer(&own,&stall,location,offer,quote),"No cave sale with empty cargo");
    Era::store(Era::CaveGoods,own.id*8,3);
    check(Era::caveOffer(&own,&stall,location,offer,quote) && quote.item==0 &&
          quote.gold==9000 && strstr(quote.prompt,"9000") && Era::read(Era::CaveGoods,own.id*8)==3,
          "Level three shrine offers 3000 per item without consuming the cargo");
    long& gold=gpGame->player[0].resources[GOLD];
    long savedGold=gold;
    gold=LONG_MAX-8999;
    Era::caveSale(&own,&stall,location,true);
    check(gold==LONG_MAX-8999 && Era::read(Era::CaveGoods,own.id*8)==3,
          "An overflowing cave sale leaves the treasury and goods untouched");
    gold=savedGold;
    Era::store(Era::CaveGoods,own.id*8,0);

    hero* rival=gpGame->GetHero(eHeroHalon);
    hero saved=*rival;
    rival->initialize(eHeroHalon);
    rival->playerOwner=5;
    rival->mapX=5; rival->mapY=5; rival->mapZ=0;
    rival->heroArmy.Initialize();
    rival->heroArmy.Add(eCreaturePikeman,1,1);
    check(rival->equip_artifact(eArtifactSpeculum,eArtifactSlotAny) &&
          rival->equip_artifact(eArtifactTomeOfAirMagic,eArtifactSlotAny),
          "Equip a rival with two different rogue targets");
    Era::Visit visit={0};
    visit.site=57;
    visit.player=0;
    visit.hero=own.id;
    visit.human=1;
    Era::caveOffers(visit);
    check(visit.thief==eHeroHalon && visit.loot==eArtifactTomeOfAirMagic,
          "Rogues choose the higher priority equipped artifact");
    Era::store(Era::RoguePlans,2*eHeroHalon+1,1);
    Era::caveOffers(visit);
    check(visit.thief!=eHeroHalon,"An outstanding theft prevents targeting the same hero again");
    Era::store(Era::RoguePlans,2*eHeroHalon+1,0);
    *rival=saved;

    Era::VisitResult choice={0};
    choice.enemy=eCreatureRogue;
    choice.quantity=70;
    choice.severity=3;
    armyGroup guards;
    {
        Era::LandmarkBattle scene(own,visit,choice,guards);
        int hex=-1;
        check(Era::arenaTerrain(2)==6 && Era::skipTactics() && Era::skipMachines() &&
              Era::siteHex(0,0,-1)==96 && Era::siteHex(1,6,-1)==146 &&
              Era::hazard(0,hex)==1 && hex==40 && guards.numTroops[2]==10 &&
              guards.get_creature_total()==70,"Cave distributes guards and applies the flame layout");
        {
            choice.severity=10;
            armyGroup mirror;
            Era::LandmarkBattle reflection(own,visit,choice,mirror);
            check(mirror.numTroops[2]==42 && mirror.numTroops[1]==10 &&
                  Era::siteHex(0,0,-1)==39,"Mirror cave matches occupied army slots");
        }
        check(Era::siteHex(0,0,-1)==96,"Ending a nested fight restores the previous cave");
    }
    check(Era::arenaTerrain(2)==2 && !Era::skipMachines() && !Era::skipTactics() &&
          Era::siteHex(0,0,-1)==-1,"Cave effects expire when combat ends");
}

// Use a real surface with single-cell templates. Each row has eight
// entrances. Exclude customized sites and preserve the last ordinary one.
//   @ @ @ @ @ @ @ @   rally flags      -> market
//   @ @ @ @ @ @ @ @   first shrines    -> tower
//   @ @ @ @ @ @ @ @   treasure chests  -> trapped chests
static void checkWoGPlacements()
{
    game* previous=gpGame;
    unsigned short* previousExtra=mapExtra;
    mapExtra=NULL;
    int width=MAP_WIDTH,height=MAP_HEIGHT;
    gpGame=new game;
    loadEmptySurface();
    NewfullMap& map=gpGame->worldMap;
    CSprite blank("site",RType_advobj,32,32);
    const TAdventureObjectType kind[]={RALLY_FLAG,SHRINE1,TREASURE_CHEST,PYRAMID,PYRAMID,
                                      CREATURE_BANK,WINDMILL,WITCH_HUT,CAMPFIRE};
    const int subtype[]={0,0,0,51,9,6,0,0,0};
    const int threshold[]={10,60,50};
    int i;
    for (i=0; i<9; ++i) {
        CObjectType shape;
        shape.Type=kind[i];
        shape.Extra=subtype[i];
        shape.ImageName="site";
        shape.Width=shape.Height=1;
        shape.IsUnderlay=false;
        shape.m_mapTypeId=i;
        unsigned trigger=CObjectType::_getBitPos(0,0);
        shape.PlacementMask.set(trigger);
        shape.PassableMask.set();
        shape.PassableMask.reset(trigger);
        shape.TriggerMask.set(trigger);
        map.m_objectTypeTemplates[kind[i]].push_back(shape);
        map.ObjectTypes.push_back(shape);
        map.Sprites.push_back(&blank);
    }
    map.set_base_type_ids();
    int hits[3]={0};
    for (int seed=0; seed<32; ++seed) {
        map.Objects.clear();
        bool replace[24]={false};
        int row;
        for (row=0; row<3; ++row) {
            for (int column=0; column<8; ++column) {
                int id=row*8+column;
                type_point pos(2+column*4,2+row*4,0);
                NewmapCell* tile=gpGame->get_cell(pos);
                *tile=NewmapCell();
                map.Objects.push_back(CObject(pos.x,pos.y,0,row,0));
                map.PlaceObject(id,true);
                Era::store(Era::Coffer,Era::tile(pos),0);
                tile->artifact_info.custom=column==seed%7;
            }
        }
        // Object construction also draws a frame offset. Start measuring
        // after the map exists so we compare only placement draws.
        SRand(2306+seed);
        for (int index=0; index<24; ++index) {
            if (index%8==7 || index%8==seed%7)
                continue;
            replace[index]=Random(0,99)<threshold[index/8];
            Era::roll16();
        }
        int next=Random(0,32767);
        SRand(2306+seed);
        Era::placeLandmarks();
        bool ok=Random(0,32767)==next;
        for (int id=0; id<24; ++id) {
            row=id/8;
            type_point pos(2+(id%8)*4,2+row*4,0);
            NewmapCell* tile=gpGame->get_cell(pos);
            int type=replace[id] && row<2 ? row+3 : row;
            int trap=replace[id] && row==2 ? 1 : 0;
            if (tile->type!=kind[type] || tile->objectIndex!=subtype[type] ||
                tile->object_type_index!=id || map.Objects[id].TypeID!=type ||
                !tile->is_trigger || Era::read(Era::Coffer,Era::tile(pos))!=trap) {
                if (ok) printf("Placement seed %d, object %d, expected type %d, got %d\n",
                               2306+seed,id,type,map.Objects[id].TypeID);
                ok=false;
            } else if (replace[id])
                ++hits[row];
        }
        check(ok,"WoGify preserves the last source, authored objects, entrances and random stream");
    }
    check(hits[0]>0 && hits[1]>0 && hits[2]>0,"Market, Arcane Tower and trapped chest all placed");
    // A row of Dragon Fly Hives is eligible for World Changes. The last
    // bank stays intact even if its roll would also propose a conversion.
    for (int slot=0; slot<24; ++slot)
        *map.cell(2+slot%8*4,2+slot/8*4,0)=NewmapCell();
    map.Objects.clear();
    memset(gpGame->m_ssDisabled,false,sizeof(gpGame->m_ssDisabled));
    for (i=0; i<24; ++i) {
        map.Objects.push_back(CObject(i+2,20,0,5,0));
        map.PlaceObject(i,true);
    }
    SRand(2306);
    Era::convertWorld(false);
    int conversions[3]={0};
    for (i=0; i<23; ++i) {
        int type=map.Objects[i].TypeID;
        if (type>=6 && type<=8 && map.cell(i+2,20,0)->type==kind[type])
            ++conversions[type-6];
    }
    check(conversions[0] && conversions[1] && conversions[2] && map.Objects[23].TypeID==5,
          "World Changes places mills, huts and campfires while retaining a Dragon Fly Hive");
    map.Sprites.clear();
    delete gpGame;
    delete[] mapExtra;
    mapExtra=previousExtra;
    gpGame=previous;
    MAP_WIDTH=width;
    MAP_HEIGHT=height;
}

static void checkWoG()
{
    type_game_type version=gpGame->iGameType;
    gpGame->iGameType=GAME_TYPE_SOD;
    checkWoGCounterSpells();
    checkWoGFirstAid();
    checkWoGSkills();
    checkWoGCompanions();
    checkWoGWeeks();
    checkWoGScrollCasts();
    checkWoGCombat();
    checkWoGDialogs();
    checkWoGVisits();
    checkWoGCave();
    checkWoGPlacements();
    gpGame->iGameType=version;
}
