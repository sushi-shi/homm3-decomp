// Run the same script order and settings as the launcher's WoG preset.
#include "wog_preset.h"
#include "advmgr.h"
#include "button.h"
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
        TestBattle match;
        combatManager& b=*match.battle;
        b.Heroes[1]=&own;
        b.currControl=b.currArmyGroup=COMBAT_ATTACKER;
        b.currArmyIndex=0;
        b.Armies[0][0].Init(eCreaturePikeman,10,NULL,COMBAT_ATTACKER,0,87,0);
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
            b.giNextAction=COMBAT_ACTION_CAST_SPELL;
            b.giNextActionExtra=eSpellBless;
            b.giNextActionGridIndex=combatManager::INVALID_HEX_INDEX;
            Era::counterSpell(b);
            if ((b.giNextAction==COMBAT_ACTION_SKIP_TURN)!=(draw<row.chance) || SRandom(0,32767)!=next)
                valid=false;
            Era::resumeTurn(NULL);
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
        h.playerOwner=5;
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
        field.begin(left ? &h : NULL,left ? NULL : &h,left ? &group : NULL,left ? NULL : &group,false);
        group.numTroops[slot]=1;
        SRand(seeds[row.roll]);
        Random(1,50);
        Random(0,6);
        int next=Random(0,32767);
        SRand(seeds[row.roll]);
        field.reward(left ? &h : NULL,left ? NULL : &h,left ? 0 : 1,false);
        referenceCheck(akCreatureTypeTraits[row.unit].hitPoints==row.health &&
                       group.numTroops[slot]==1+row.revived && Random(0,32767)==next,
                       row.line,"First Aid restores casualties and consumes only its two rolls");
    }
}

// The first seed whose Expert Scouting roll gives this find.
static int seedForFind(int find)
{
    for (int seed=1; seed<100000; ++seed) {
        SRand(seed);
        if (Random(0,599)==find)
            return seed;
    }
    check(false,"Reach a Scouting find with the native generator");
    return 0;
}

static void checkWoGSkills()
{
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner=5;
    own.SSLevel[eSecSkillEagleEye]=0;
    int rank;
    for (rank=0; rank<kNumPrimarySkills; ++rank)
        if (!gStatNames[rank])
            gStatNames[rank]="Skill";
    for (rank=0; rank<=3; ++rank) {
        own.SSLevel[eSecSkillLearning]=rank;
        bool training=true;
        for (int seed=0; seed<100; ++seed) {
            const int before=seed%3 == 2 ? Era::primaryLimit() : seed%3 ? 99 : 1;
            int stat, sum=0;
            for (stat=0; stat<4; ++stat)
                own.SetPrimarySkill(stat,before);
            SRand(seed);
            int roll=rank ? Random(1,100) : 0;
            // Script 75, line 320: the skill is drawn only after a hit.
            const bool hit=rank && roll<=5+15*rank;
            const int gained=hit ? Random(0,3) : 0;
            int next=Random(0,32767);
            SRand(seed);
            enterLevel(&own);
            for (stat=0; stat<4; ++stat)
                sum+=own.GetStoredPrimarySkill(stat);
            const int increase=hit && before<Era::primaryLimit();
            if (sum!=4*before+increase || own.GetStoredPrimarySkill(gained)!=before+increase)
                training=false;
            if (Random(0,32767)!=next)
                training=false;
        }
        check(training,"Learning draws a skill only after a hit and increases that one");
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
        if (Random(0,99)>=60)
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
        Era::skillWeek(&own,false);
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
    SRand(seedForFind(1));
    Era::scoutLand(&own);
    check(own.mana==32767,"Scouting mana gain saturates at the hero field limit");
    SRand(seedForFind(9));
    Era::scoutLand(&own);
    check(own.currMobility==1200,"Scouting grants 400 movement on a free land tile");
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

    // A computer hero gains experience after every battle, even without a henchman.
    hero* rival=gpGame->GetHero(eHeroSolmyr);
    hero stored=*rival;
    rival->initialize(eHeroSolmyr);
    int turn=giCurPlayer;
    giCurPlayer=1;
    rival->playerOwner=-1;
    bool human=gpGame->player[1].isHuman;
    gpGame->player[1].isHuman=false;
    Era::trainHenchmen(rival,NULL);
    Era::Henchman npc;
    check(Era::henchState(rival->id,npc) && npc.unit==-1 && npc.experience>=6 && npc.experience<=10,
          "a computer hero that lost trains its henchman");
    gpGame->player[1].isHuman=true;
    int trained=npc.experience;
    Era::trainHenchmen(rival,NULL);
    check(Era::henchState(rival->id,npc) && npc.experience==trained,
          "a player without a henchman trains nobody");
    gpGame->player[1].isHuman=human;
    giCurPlayer=turn;
    Era::resetHench(rival->id);
    *rival=stored;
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

// A battle against wandering monsters needs them on the map.
class MonsterPlace {
    NewmapCell* cell;
    NewmapCell saved;
public:
    MonsterPlace(int x,int y) : cell(gpGame->worldMap.cell(x,y,0)), saved(*cell)
    {
        cell->type=MONSTER;
    }
    ~MonsterPlace() { *cell=saved; }
};

static void checkWoGScrollCasts()
{
    MonsterPlace wild(6,6);
    int i;
    for (i=0; i<sizeof(Recorded::scroll)/sizeof(Recorded::scroll[0]); ++i) {
        const Recorded::Scroll& row=Recorded::scroll[i];
        const char* hint=Era::scrollHint(row.spell);
        referenceCheck(hint && (strstr(hint,"{Living Scroll}")!=NULL)==row.valid,row.line,"Living scroll eligibility");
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
        Era::clearRounds();
        for (b.turn_number=1; Era::roundNow()<row.round; ++b.turn_number)
            Era::countRound(b);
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
        Era::battleAction(b, Era::RoundBegins, NULL);
        Era::battleAction(b, Era::AfterOrder, row.actor<21 ? &ally : &enemy, COMBAT_ACTION_ARMY_MOVE, COMBAT_ACTION_ARMY_MOVE);
        referenceCheck(equipped && own.mana==mana && b.currControl==row.actor/21 &&
                       (enemy.get_total_hit_points(false)<hp)==(row.spell==eSpellMagicBolt) &&
                       (enemy.get_spell_time(eSpellCurse)>0)==(row.spell==eSpellCurse) &&
                       (enemy.get_spell_time(eSpellWeakness)>0)==(row.spell==eSpellWeakness) &&
                       (enemy.get_spell_time(eSpellMuckAndMire)>0)==(row.spell==eSpellMuckAndMire),
                       row.line,"Living scroll spell actually cast");
        b.cmbtHero[0]=NULL;
    }
}

static void equipLivingScrolls(hero& own, SpellID spell)
{
    bool equipped=true;
    for (int i=0; i<5; ++i) {
        TArtifactSlot slot=i==4 ? eArtifactSlotMisc5 : TArtifactSlot(eArtifactSlotMisc1+i);
        if (own.get_artifact(slot).type!=eArtifactNone)
            own.remove_artifact(slot);
        if (!own.equip_artifact(type_artifact(spell),slot))
            equipped=false;
    }
    check(equipped,"Equip five living scrolls");
}

static void checkScrollWalls(combatManager& b,hero& own,const type_point& location)
{
    army& enemy=b.Armies[1][0];
    const int origin=enemy.gridIndex;
    // At 35 a tall wall covers 35, 19 and 1. At 18 only a short wall fits.
    //    1
    //  18 19
    //   35
    const struct Wall {
        int base,next;
        TSkillMastery school;
        int blockedByArmy,length;
    } cases[]={
        {35,19,eMasteryAdvanced,0,3}, {35,19,eMasteryExpert,0,3},
        {35,19,eMasteryAdvanced,1,0}, {18,1,eMasteryNone,0,2},
        {18,1,eMasteryAdvanced,0,0}, {1,1,eMasteryNone,0,0}
    };
    for (int kind=0; kind<2; ++kind) {
        const bool fire=kind!=0;
        equipLivingScrolls(own,fire ? eSpellFireWall : eSpellStoneWall);
        b.m_magicTerrain=fire ? MAGIC_TERRAIN_FIERY_FIELDS : MAGIC_TERRAIN_ROCKLANDS;
        for (int i=0; i<sizeof(cases)/sizeof(cases[0]); ++i) {
            const Wall& wall=cases[i];
            own.SSLevel[fire ? eSecSkillSchoolOfFireMagic : eSecSkillSchoolOfEarthMagic]=wall.school;
            b.RemoveArmyFromGrid(enemy);
            enemy.gridIndex=wall.blockedByArmy ? 1 : origin;
            b.PlaceArmyInGrid(enemy,enemy.gridIndex);
            for (int hex=0; hex<COMBAT_GRID_CELLS; ++hex)
                b.cell[hex].attributes=(hex==wall.base || hex==wall.next || hex==1) ? 0 : hexcell::IS_BLOCKED;
            Era::actionSetup(b,location);
            Era::battleAction(b, Era::RoundBegins, NULL);
            Era::battleAction(b, Era::AfterOrder, &b.Armies[0][0], COMBAT_ACTION_ARMY_MOVE, COMBAT_ACTION_ARMY_MOVE);
            const int flag=fire ? hexcell::IS_FIREWALL : hexcell::IS_STONEWALL;
            if (!wall.length)
                check(b.Obstacles.empty(),"A scroll cannot place a partial wall or overlap an army");
            else
                check(b.Obstacles.size()==(fire ? wall.length : 1) && b.Obstacles[0].grid_index==wall.base &&
                      (fire || b.Obstacles[0].info->numSquares==wall.length) &&
                      (b.cell[wall.base].attributes & b.cell[wall.next].attributes & b.cell[1].attributes & flag),
                      wall.length==3 ? "An advanced scroll wall fits all three free cells" :
                                       "Elemental terrain does not extend a two-cell scroll wall");
            while (!b.Obstacles.empty()) {
                b.RemoveObstacle(b.Obstacles.size()-1);
                b.Obstacles.pop_back();
            }
        }
    }
    own.SSLevel[eSecSkillSchoolOfEarthMagic]=eMasteryNone;
    own.SSLevel[eSecSkillSchoolOfFireMagic]=eMasteryNone;
    b.RemoveArmyFromGrid(enemy);
    enemy.gridIndex=origin;
    b.PlaceArmyInGrid(enemy,origin);
    for (int hex=0; hex<COMBAT_GRID_CELLS; ++hex)
        b.cell[hex].attributes=0;
    b.m_magicTerrain=MAGIC_TERRAIN_INVALID;
}

static void checkWoGCombat()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero& own = *gpGame->GetHero(eHeroSolmyr);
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
    hero& other = *gpGame->GetHero(eHeroCragHack);
    other.initialize(eHeroCragHack);
    other.playerOwner=5;
    b.Heroes[1]=&other;
    Era::store(Era::ChestHex,own.id,12);
    Era::store(Era::ChestHex,other.id,1);
    Era::store(Era::BookClosed,0,0);
    const int owner=b.iPlayer[1];
    // This encounter may select manual combat. Its lifetime ends before
    // the next fight starts in TestBattle's windowless quick mode.
    {
        Era::BattlePreparation blessings(&own, other.playerOwner);
        blessings.effects(&own, &other);
        b.iPlayer[1]=5;
        b.numArmies[0]=2;
        b.Armies[0][1].Init(eCreatureBallista,1,&own,COMBAT_ATTACKER,1,52,1);
        Era::applyChestCurses(b);
        check(!b.Armies[0][1].get_spell_time(eSpellWeakness),"Chest curses pass over war machines");
        b.numArmies[0]=1;
        check(ally.get_spell_time(eSpellWeakness)==255 && ally.get_spell_time(eSpellMuckAndMire)==255 &&
              !ally.get_spell_time(eSpellDisease) && !enemy.get_spell_time(eSpellWeakness),
              "Chest curses select only the hero's troops and the stored effects");
        check(enemy.get_spell_time(eSpellDisease)==255 && !ally.get_spell_time(eSpellDisease),
              "the defender has a separate trap without opening a spellbook");
        ally.CancelIndividualSpell(eSpellWeakness);
        ally.CancelIndividualSpell(eSpellMuckAndMire);
        enemy.CancelIndividualSpell(eSpellDisease);
        Era::store(Era::BookClosed,0,1);
        Era::applyChestCurses(b);
        check(enemy.get_spell_time(eSpellDisease)==255 && ally.get_spell_time(eSpellWeakness)==255,
              "each replay reapplies the same pending traps regardless of the previous spellbook result");
        blessings.restore();
    }
    check(b.IsQuickCombat(), "Completing the trapped encounter restores quick combat for the scroll fight");
    check(!Era::read(Era::ChestHex,own.id) && !Era::read(Era::ChestHex,other.id),
          "settlement clears the trap for both heroes");
    enemy.CancelIndividualSpell(eSpellDisease);
    Era::applyChestCurses(b);
    check(!enemy.get_spell_time(eSpellDisease), "the following battle begins without a trap");
    b.Heroes[1]=NULL;
    b.iPlayer[1]=owner;

    equipLivingScrolls(own,eSpellMagicBolt);
    type_point location(6,6,0);
    Era::store(Era::ScriptSeed,0,23);
    int mana=own.mana;
    int hp=enemy.get_total_hit_points(false);
    b.iPlayer[1]=5;
    Era::actionSetup(b,location);
    Era::battleAction(b, Era::RoundBegins, NULL);
    Era::battleAction(b, Era::AfterOrder, &ally, COMBAT_ACTION_ARMY_MOVE, COMBAT_ACTION_ARMY_MOVE);
    check(enemy.get_total_hit_points(false)==hp,"Living scrolls ignore opposing players");
    b.iPlayer[1]=-1;
    Era::actionSetup(b,location);
    Era::battleAction(b, Era::RoundBegins, NULL);
    Era::battleAction(b, Era::AfterOrder, &ally, COMBAT_ACTION_ARMY_MOVE, COMBAT_ACTION_ARMY_MOVE);
    check(enemy.get_total_hit_points(false)==hp,"Living scrolls ignore the guards of other places");
    MonsterPlace wild(6,6);
    equipLivingScrolls(own,eSpellTailWind);
    b.numArmies[0]=2;
    b.Armies[0][1].Init(eCreatureHalberdier,5,&own,COMBAT_ATTACKER,1,52,1);
    const struct Haste {
        TSpecialTerrainType terrain;
        TSkillMastery rank;
        TSkillMastery effective;
        const char* text;
    } cases[]={
        {MAGIC_TERRAIN_INVALID,eMasteryExpert,eMasteryAdvanced,"an Expert hero casts a scroll at Advanced"},
        {MAGIC_TERRAIN_MAGIC_PLAINS,eMasteryExpert,eMasteryAdvanced,"the cap also applies on Magic Plains"},
        {MAGIC_TERRAIN_MAGIC_PLAINS,eMasteryNone,eMasteryNone,"Magic Plains give a living scroll no bonus"},
        {MAGIC_TERRAIN_ROCKLANDS,eMasteryNone,eMasteryNone,"Rocklands give no bonus to Haste"},
        {MAGIC_TERRAIN_MAGIC_CLOUDS,eMasteryNone,eMasteryNone,"Magic Clouds give a living scroll no bonus"},
        {MAGIC_TERRAIN_MAGIC_CLOUDS,eMasteryBasic,eMasteryBasic,"the scroll keeps a learned Basic school"}
    };
    for (int i=0; i<sizeof(cases)/sizeof(cases[0]); ++i) {
        b.m_magicTerrain=cases[i].terrain;
        own.SSLevel[eSecSkillSchoolOfAirMagic]=cases[i].rank;
        Era::actionSetup(b,location);
        Era::battleAction(b, Era::RoundBegins, NULL);
        Era::battleAction(b, Era::AfterOrder, &ally, COMBAT_ACTION_ARMY_MOVE, COMBAT_ACTION_ARMY_MOVE);
        int targets=0;
        for (int j=0; j<2; ++j)
            if (b.Armies[0][j].get_spell_time(eSpellTailWind)>0) {
                ++targets;
                check(b.Armies[0][j].get_spell_level(eSpellTailWind)==cases[i].effective,cases[i].text);
                b.Armies[0][j].CancelIndividualSpell(eSpellTailWind);
            }
        check(targets==1 && b.m_magicTerrain==cases[i].terrain &&
              b.currControl==COMBAT_DEFENDER && own.mana==mana,cases[i].text);
    }
    check(b.targetMastery(own,eSpellTailWind,combatManager::eCasterHero)==eMasteryExpert,
          "ordinary hero casts retain the terrain bonus");
    b.numArmies[0]=1;
    own.SSLevel[eSecSkillSchoolOfAirMagic]=eMasteryNone;
    checkScrollWalls(b,own,location);
    equipLivingScrolls(own,eSpellMagicBolt);
    Era::actionSetup(b,location);
    Era::battleAction(b, Era::RoundBegins, NULL);
    {
        Era::BattleStorage inner;
        Era::BattleAction empty = {0};
        empty.stage = Era::RoundBegins;
        Era::snapshotScrolls(b, empty);
        check(!empty.hand.scrolls && !empty.hand.chance, "A nested battle has its own Living Scroll hand");
        Era::resetScrollChance();
    }
    Era::battleAction(b, Era::AfterOrder, &ally, COMBAT_ACTION_CAST_SPELL, COMBAT_ACTION_CAST_SPELL);
    check(enemy.get_total_hit_points(false)==hp,"A hero spell cannot spend the Living Scroll roll");
    Era::battleAction(b, Era::AfterOrder, &ally, COMBAT_ACTION_ARMY_MOVE, COMBAT_ACTION_ARMY_MOVE);
    check(enemy.get_total_hit_points(false)<hp && b.currControl==1 && own.mana==mana &&
          own.get_artifact(eArtifactSlotMisc1).type==eArtifactSpellScroll,
          "Five living scrolls guarantee a free spell against neutrals and restore control");
    hp=enemy.get_total_hit_points(false);
    Era::battleAction(b, Era::AfterOrder, &enemy, COMBAT_ACTION_ARMY_MOVE, COMBAT_ACTION_ARMY_MOVE);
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
    Era::loadVolley();
    Era::openingVolley(b);
    check(enemy.get_total_hit_points(false)<hp && b.Armies[1][1].numTroops==1,
          "Opening volley selects the stack with more removable fighting strength");
    b.cmbtHero[0]=NULL;
    check(engine.numTroops==3 && engine.sMonInfo.numShots==shots &&
          b.currControl==1 && b.currArmyGroup==1 && b.currArmyIndex==0 &&
          Era::volleyDamage(&engine,10)==10,"Opening volley restores the machine and current turn");
}

static void checkEnemyHeroControls()
{
    heroWindow screen(0,0,10,10,0);
    button controls[18];
    int i;
    for (i=0; i<18; ++i) {
        controls[i].id=short(121+i);
        screen.AddWidget(&controls[i],0);
    }
    Era::hideEnemyHeroControls(screen);
    const int both=widget::WIDGET_ACTIVE|widget::WIDGET_DRAWN;
    bool hidden=true;
    for (i=0; i<18; ++i)
        if ((controls[i].status&both)!=(i==0 || i==17 ? both : 0))
            hidden=false;
    check(hidden,"Mysticism hides controls 122 through 137 and leaves both neighbors active");

    message click;
    click.id=MESSAGE_WIDGET;
    bool matches=true;
    for (int item=-1; item<=139; ++item) {
        click.codeY=item;
        const bool block=item>=0 && item<=138 && item!=19 && item!=77 && item!=78 && item!=107;
        click.codeX=widget::WIDGET_SELECT;
        if (Era::blockEnemyHeroClick(click)!=block)
            matches=false;
        click.codeX=widget::WIDGET_DESELECT;
        if (Era::blockEnemyHeroClick(click)!=block)
            matches=false;
        click.codeX=widget::WIDGET_RIGHT_SELECT;
        if (Era::blockEnemyHeroClick(click))
            matches=false;
    }
    check(matches,"Mysticism blocks enemy army changes but leaves inspection and backpack scrolling available");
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
    const char* warning = "The new name holds the sign %. The old name stays.";
    std::string newName = "Highcastle";
    Headless::lines.push_back(Headless::TypedLine("100%"));
    Headless::expectedReport = warning;
    check(!Era::rename(Era::TownName, player, newName.c_str(), newName) && newName == "Highcastle" &&
          Headless::expectedReport.empty(), "A percent sign leaves the old town name intact");
    Headless::lines.push_back(Headless::TypedLine("West Gate"));
    check(Era::rename(Era::TownName, player, newName.c_str(), newName) && newName == "West Gate",
          "A safe town name works immediately after a rejected edit");
    newName = "Solmyr";
    Headless::lines.push_back(Headless::TypedLine("%Hero"));
    Headless::expectedReport = warning;
    check(!Era::rename(Era::HeroName, player, newName.c_str(), newName) && newName == "Solmyr" &&
          Headless::expectedReport.empty(), "A percent sign leaves the old hero name intact");
    Headless::expectedReport = "";
    Headless::lines.push_back(Headless::TypedLine("Thunderstriker"));
    check(Era::rename(Era::HeroName, player, newName.c_str(), newName) && newName == "Thunderstrik",
          "A hero name keeps the first twelve characters");
    char tooLong[65];
    memset(tooLong,'x',sizeof(tooLong)-1);
    tooLong[64]=0;
    memset(&city,0,sizeof(city));
    memset(&personal,0,sizeof(personal));
    check(Era::nameHint(Era::TownName,(player+1)%8,"Rival",hint) &&
          Era::requestName(Era::TownName,(player+1)%8,"Rival",city) && !city.prompt[0] &&
          !(Era::requestName(Era::HeroName,(player+1)%8,"Rival",personal) && personal.prompt[0]) &&
          !Era::requestName(Era::HeroName,player,tooLong,personal),
          "Foreign and oversized names never open the rename dialog, but every town shows the hint");

    hero mage;
    mage.initialize(eHeroSolmyr);
    mage.playerOwner=player;
    mage.mana=15;
    mage.currMobility=500;
    mage.SSLevel[eSecSkillMysticism]=eMasteryBasic;
    {
        Era::Listener listener;
        Era::CalendarPlan weekView={0};
        weekView.phase=Era::CalendarDrawSeer;
        weekView.weekday=2;
        weekView.ranks[1]=mage.SSLevel[eSecSkillMysticism];
        weekView.ranks[2]=eMasteryExpert;
        Era::CalendarPlanResult week={0};
        for (bool more=Era::firstListener(Era::onCalendarPlan,listener); more; more=Era::nextListener(listener))
            if (Era::emitOne(listener,weekView,week) && week.reader)
                break;
        Era::ScreenCommand command={0};
        command.screen=Era::TownScreen;
        command.device=Era::InputRight;
        command.down=true;
        command.role=Era::TargetGuild;
        command.player=player;
        command.hero=mage.id;
        command.sight.rank=eMasteryBasic;
        command.sight.mana=mage.mana;
        command.sight.guild=1;
        command.sight.town=eTownCastle;
        strcpy(command.sight.hero,mage.name);
        strcpy(command.sight.subject,"Whitestone");
        Era::ScreenCommandResult answer={0};
        check(week.reader==2 && !Era::screenCommand(command,answer,listener),
              "The first basic mystic predicts the week but cannot inspect a guild");
        command.sight.rank=eMasteryAdvanced;
        command.sight.guild=3;
        check(Era::screenCommand(command,answer,listener) && answer.action==Era::RequestInspect &&
              answer.inspect.mana==15 && answer.inspect.movement && answer.inspect.levels==4 &&
              strstr(answer.notice,"Whitestone") && mage.currMobility==500 && mage.mana==15,
              "Guild forecast quotes all remaining mana and movement before consent");
        command.sight.guild=4;
        check(!Era::screenCommand(command,answer,listener),
              "Castle cannot forecast a fifth guild level");
        command.screen=Era::AdventureScreen;
        command.role=Era::TargetEnemyHero;
        command.sight.rank=eMasteryExpert;
        command.sight.radius=mage.GetVisibility();
        strcpy(command.sight.subject,"Enemy");
        int edge=command.sight.radius+1;
        command.sight.dist2=edge*edge;
        check(!Era::screenCommand(command,answer,listener),"Expert inspection stops at the scouting radius");
        --command.sight.dist2;
        check(Era::screenCommand(command,answer,listener) && answer.action==Era::RequestInspect &&
              answer.inspect.mana==5 && !answer.inspect.movement && strstr(answer.notice,"Enemy"),
              "Expert inspection respects the strict visibility boundary");
    }
    checkEnemyHeroControls();

    int index=gpGame->generatorPool.size();
    gpGame->generatorPool.resize(index+1);
    generator& home=gpGame->generatorPool[index];
    home.genClass=CREATURE_GENERATOR_1;
    home.genType=0;
    home.mapX=4; home.mapY=6; home.mapZ=0;
    home.Initialize(player);
    home.population[0]=27;
    NewmapCell& tile=*gpGame->worldMap.cell(4,6,0);
    NewmapCell before=tile;
    tile.type=CREATURE_GENERATOR_1;
    tile.is_trigger=true;
    type_point door(4,6,0), elsewhere(5,6,0);
    const char* name=gCreatureGenerator1Names[0];
    const char* color=gOwnedByColor[player];
    gCreatureGenerator1Names[0]="Guardhouse";
    gOwnedByColor[player]="Red";
    Era::DwellingStock stock;
    check(Era::dwellingStock(&tile,door,NULL,player,stock) &&
          !strcmp(stock.notice,"{Guardhouse}\n\nRed") && stock.types[0]==RES_MONSTER &&
          stock.details[0]==((27<<16)|home.type[0]) && stock.types[1]==-1 && !stock.details[1],
          "Right click on an allied dwelling includes its title, owner and exact stock");
    home.mapX=MAP_WIDTH+4; home.mapY=5;
    check(!Era::dwellingStock(&tile,door,NULL,player,stock),
          "An out-of-range entrance cannot point into the next row");
    home.mapX=4; home.mapY=6;
    mage.mapX=4; mage.mapY=6; mage.mapZ=0;
    check(!Era::dwellingStock(&tile,door,&mage,player,stock),
          "A click on the active hero in the doorway keeps the usual hero popup");
    check(Era::dwellingStock(&tile,elsewhere,&mage,player,stock),
          "A click beside the hero still counts the creatures");
    tile.type=HERO;
    check(!Era::dwellingStock(&tile,door,NULL,player,stock),
          "Another hero in the doorway keeps the usual hero popup");
    tile=before;
    check(!Era::dwellingStock(&tile,door,NULL,player,stock),"Only a dwelling's own tiles show its stock");
    gCreatureGenerator1Names[0]=name;
    gOwnedByColor[player]=color;
    home.set_owner(-1);
    gpGame->generatorPool.resize(index);
}

template <class From, class To> static void replaceMember(From from, To to);

struct SphinxScreen {
    void redraw(bool) {}
};

static void checkSphinxAnswers(hero& who, NewmapCell& skull, const type_point& yard)
{
    // Use the real WoG table with a deterministic riddle. The second row
    // has an empty alternate. Avoid an equipment lock for the wrong replies.
    static const char* const answers[] = {"M", "  the   LETTER m  ", "The letter N", " carpet ", "  "};
    static const bool correct[] = {true, true, false, true, false};
    void (advManager::*draw)(bool) = &advManager::CompleteDraw;
    replaceMember(draw, &SphinxScreen::redraw);
    static advManager view;
    advManager* const saved = gpAdvManager;
    gpAdvManager = &view;
    int first = -1;
    for (int i = 0; i < 5; ++i) {
        int seed;
        for (seed = 1; seed < 10000; ++seed) {
            SRand(seed);
            if (Random(0,128) == (i >= 3) && Random(1,48) > 7)
                break;
        }
        check(seed < 10000, "select a specific Sphinx riddle");
        Headless::silence();
        Headless::lines.push_back(Headless::TypedLine(answers[i]));
        who.currMobility = 0x500;
        SRand(seed);
        check(useLandmark(&who, &skull, yard, true) && Headless::lines.empty() &&
              !who.currMobility && Headless::heard(Era::wogText(correct[i] ? 190 : 191)),
              "The Sphinx accepts either named answer and rejects a blank or unrelated reply");
        std::vector<Era::FateLine> fates;
        Era::listFates(&who, fates);
        check(fates.size() == 1, "The Sphinx gives one reward or penalty");
        if (fates.size() == 1) {
            if (i == 0)
                first = fates[0].kind;
            if (i == 1)
                check(fates[0].kind == first, "The letter M wins the same blessing as M");
        }
        Era::liftFates(&who);
    }
    gpAdvManager = saved;
}

static void checkWoGVisits()
{
    hero& own = *gpGame->GetHero(eHeroSolmyr);
    own.initialize(eHeroSolmyr);
    own.playerOwner=0;
    own.numSSs=0;
    memset(own.SSOrder,0,sizeof(own.SSOrder));
    memset(own.SSLevel,0,sizeof(own.SSLevel));
    own.SetSS(eSecSkillLearning,eMasteryAdvanced);
    own.currMobility=500;
    i32& gold=gpGame->player[0].resources[GOLD];
    i32 previous=gold;
    gold=1999;
    Era::Visit e={0};
    e.site=51;
    e.x=11; e.y=12;
    e.hero=own.id;
    e.human=1;
    e.week=e.day=1;
    e.choice=-1;
    Era::VisitResult hail={0},menu={0},price={0},poor={0},deal={0};
    check(Era::visitStep(&own,e,hail) && hail.action==4 && hail.phase==1 &&
          strstr(hail.prompt,"2000 gold coins"),"The Market of Time greets every hero first");
    e.phase=hail.phase;
    // 69 wog, lines 176-201: IF:N with the pictures of eight skills and Cancel.
    check(Era::visitStep(&own,e,menu) && menu.action==15 && menu.phase==10 &&
          menu.box.kind==Era::BoxChooseOrCancel && menu.box.pictures[0].kind==RES_SECONDARY_SKILL &&
          menu.box.pictures[0].number==eSecSkillLearning*3+4 && menu.box.pictures[1].kind==-1,
          "Market lists the hero's one skill");
    e.phase=menu.phase;
    e.choice=0;
    e.selection=menu.keys[e.choice];
    check(e.selection.id==eSecSkillLearning+1 && Era::visitStep(&own,e,price) && price.action==10 && price.phase==100+eSecSkillLearning &&
          price.pictures[0].kind==RES_SECONDARY_SKILL && price.pictures[0].id==eSecSkillLearning*3+4 &&
          strstr(price.prompt,"for 2000 gold"),"The question shows the picture of the skill");
    e.phase=price.phase;
    e.choice=1;
    check(Era::visitStep(&own,e,poor) && poor.skill==-1 && !poor.payment.change[GOLD] &&
          !poor.action && poor.movement==500 && strstr(poor.prompt,"enough money"),
          "Market rejects a purchase one gold short without consuming the skill");
    gold=2000;
    own.currMobility=499;
    Era::VisitResult tired={0};
    check(Era::visitStep(&own,e,tired) && tired.reply==Era::VisitReplyRefuse && tired.skill==-1 &&
          !tired.payment.change[GOLD] && tired.movement==499, "Market rechecks movement after confirmation");
    own.currMobility=500;
    check(Era::visitStep(&own,e,deal) && deal.skill==eSecSkillLearning && !deal.rank &&
          Era::applyVisit(&own,e,deal) && !gold && !own.currMobility &&
          !own.SSLevel[eSecSkillLearning] && !own.numSSs,
          "Exact funds and movement pay for a complete skill removal");
    {
        // 69 wog 119 lists a skill without a place too, and 240 takes it with HE:S. A skill
        // with a place leaves it to the last one.
        hero many=own;
        for (int skill=0; skill<9; ++skill)
            if (skill<8)
                Era::setSkill(&many,skill,1);
            else
                many.SSLevel[skill]=1;
        Era::VisitResult sale={0};
        many.currMobility=500;
        gold=4000;
        e.movement=500;
        e.phase=100+8;
        e.selection.id=8+1;
        bool sold=Era::visitStep(&many,e,sale) && Era::applyVisit(&many,e,sale);
        check(sold && gold==2000 && !many.SSLevel[8] && many.numSSs==8 && !many.GetNthSS(0) &&
              many.GetNthSS(7)==7,"Forgetting a skill without a place leaves the visible ones alone");
        many.currMobility=500;
        e.phase=100+2;
        e.selection.id=2+1;
        memset(&sale,0,sizeof(sale));
        sold=Era::visitStep(&many,e,sale) && Era::applyVisit(&many,e,sale);
        check(sold && !gold && many.numSSs==7 && many.GetNthSS(2)==7 && many.GetNthSS(6)==6,
              "The last skill takes the place of the forgotten one");
    }
    gold=previous;

    hero& visitor = *gpGame->GetHero(eHeroGier);
    visitor = own;
    visitor.id = eHeroGier;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    Era::offerHutLesson(&visitor,eSecSkillNavigation,"Learn Navigation?");
    check(!visitor.SSLevel[eSecSkillNavigation] && Headless::answers.empty(),
          "a player can decline an ordinary Witch Hut lesson");
    visitor.playerOwner=5;
    Era::offerHutLesson(&visitor,eSecSkillNavigation,NULL);
    check(visitor.SSLevel[eSecSkillNavigation]==1 && Headless::said.size()==1,
          "a computer learns without inheriting the last player's refusal");

    LossConditionStruct loss;
    loss.Type=eLCLoseHero;
    loss.HeroID=visitor.id;
    hero fallen=visitor;
    fallen.playerOwner=NO_PLAYER;
    fallen.id=eHeroGem;
    check(!loss.heroKilled(&fallen,visitor.playerOwner) && !loss.GameLost && loss.playerLoser==NO_PLAYER,
          "an ordinary defeat in town does not trigger a protected hero loss");
    fallen.id=visitor.id;
    check(loss.heroKilled(&fallen,visitor.playerOwner) && loss.GameLost && loss.playerLoser==5,
          "a protected visitor's defeat is charged to the owner before deallocation");

    // The Death Chamber (option 70) is off here.
    const type_point yard(11,12,0);
    NewmapCell& skull = *gpGame->get_cell(yard);
    skull.type=PYRAMID;
    skull.objectIndex=15;
    skull.is_trigger=true;
    skull.extraInfo=0;
    Headless::silence();
    skull.set_pyramid(true,eSpellFlight);
    check(useLandmark(&own,&skull,yard,true) && useLandmark(&visitor,&skull,yard,false) &&
          Headless::said.empty() && skull.pyramid_is_guarded() && !visitor.is_in_spellbook(eSpellFlight),
          "an inactive Death Chamber consumes either visit without a Pyramid fight or reward");
    skull.objectIndex=0;
    check(!useLandmark(&own,&skull,yard,true) && !useLandmark(&visitor,&skull,yard,false),
          "both players retain the ordinary Pyramid visit");
    if (modFile("WoG","hmm35wog.pac")) {
        skull.object_type_index=-1;
        const TTextResource* savedText = GameText;
        std::string labels;
        for (int line=0; line<=max(GENERAL_TEXT_VISITED_OBJECT,GENERAL_TEXT_UNVISITED_OBJECT); ++line)
            labels += line==GENERAL_TEXT_VISITED_OBJECT ? "(seen)\r\n" :
                      line==GENERAL_TEXT_UNVISITED_OBJECT ? "(new)\r\n" : "other\r\n";
        TTextResource hints("GENRLTXT.TXT",labels.size(),labels.c_str());
        GameText = &hints;
        for (int popup=0; popup<2; ++popup) {
            skull.objectIndex=0;
            const char* gap = popup ? "\n\n" : " ";
            set_pyramid_help(gText,&skull,NULL,gap);
            Era::siteHint(&skull,0,popup!=0);
            check(!strcmp(gText,"Pyramid"),"without a selected hero only the Pyramid name appears");
            for (int seen=0; seen<2; ++seen) {
                skull.item_id.visited_bits=seen ? 1 : 2;
                set_pyramid_help(gText,&skull,&own,gap);
                Era::siteHint(&skull,0,popup!=0);
                check(std::string("Pyramid")+gap+(seen ? "(seen)" : "(new)")==gText,
                      "the Pyramid retains the current player's localized visit status");
            }
            skull.item_id.visited_bits=0;
            for (int version=10; version<=13; ++version) {
                skull.objectIndex=version;
                strcpy(gText,"Object");
                Era::siteHint(&skull,0,popup!=0);
                check(!strcmp(gText,"Wise and Mighty Sphinx"),"Each Sphinx has the same map name");
            }
        }
        GameText = savedText;
        // ApplySphinx 0x74E37D rolls a riddle even if the hero is too tired.
        SRand(2306);
        Random(0,128);
        int next=Random(0,32767);
        SRand(2306);
        int before=own.currMobility;
        own.currMobility=0x4ff;
        check(useLandmark(&own,&skull,yard,true) && own.currMobility==0x4ff &&
              Headless::heard("weary from travelling") && Random(0,32767)==next,
              "The Sphinx draws one riddle before declining a visit just below 1280 movement");
        checkSphinxAnswers(own, skull, yard);
        own.currMobility=before;
        Headless::silence();
    }

    Era::VisitResult door={0},tower={0};
    e.site=9;
    e.phase=0;
    e.choice=-1;
    check(Era::visitStep(&own,e,door) && door.action==10 && door.phase==1 && door.prompt[0],
          "Arcane Tower asks before it offers a trade");
    e.phase=door.phase;
    e.choice=1;
    // 74 wog, line 86: the pictures 31 to 34 and Cancel.
    check(Era::visitStep(&own,e,tower) && tower.action==15 && tower.phase==2 &&
          tower.box.kind==Era::BoxChooseOrCancel && tower.box.pictures[0].kind==31 &&
          tower.box.pictures[3].kind==34 && tower.box.pictures[4].kind==-1,
          "Arcane Tower offers four primary skills");
    e.site=57;
    e.x=13;
    e.human=1;
    e.phase=0;
    e.choice=-1;
    memset(e.memo,0,sizeof(e.memo));
    int cave=Era::tile(type_point(e.x,e.y,e.z))*8;
    Era::store(Era::LandmarkState,cave,2);
    Era::store(Era::LandmarkState,cave+1,1);
    Era::store(Era::LandmarkState,cave+2,63);
    Era::VisitResult enter={0},warn={0},challenge={0};
    check(Era::visitStep(&own,e,enter) && enter.action==12 && !strcmp(enter.choices[0],"Search") &&
          enter.pictures[0].id==53 && enter.pictures[1].id==98,"A forked cave asks with two pictures");
    e.phase=enter.phase;
    e.choice=0;
    check(Era::visitStep(&own,e,warn) && warn.action==4 && warn.prompt[0],"Troglodytes wait at the fork");
    e.phase=warn.phase;
    check(Era::visitStep(&own,e,challenge) && challenge.action==5 &&
          challenge.enemy==eCreatureInfernalTroglodyte && challenge.quantity==70 &&
          challenge.severity==1,"Seventy Infernal Troglodytes fight for the fork");
}

static void checkWoGCave()
{
    hero own;
    own.initialize(eHeroSolmyr);
    own.playerOwner=0;
    own.heroArmy.Initialize();
    own.heroArmy.Add(eCreaturePikeman,42,2);
    type_point location(10,9,0);
    NewmapCell& stall = *gpGame->get_cell(location);
    const NewmapCell previous = stall;
    stall.type = SHRINE3;
    stall.objectIndex = 0;
    stall.extraInfo = 0;
    hero& seller = *gpGame->GetHero(eHeroSolmyr);
    const hero oldSeller = seller;
    seller = own;
    i32& gold = gpGame->player[0].resources[GOLD];
    const i32 savedGold = gold;
    Headless::silence();
    enterTestSite(seller,location,true);
    check(Headless::said.empty() && gold == savedGold,"No cave sale with empty cargo");
    Era::store(Era::CaveGoods,own.id*8,3);
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    enterTestSite(seller,location,true);
    check(Headless::answers.empty() && Headless::heard("9000") && gold == savedGold &&
          Era::read(Era::CaveGoods,own.id*8) == 3,
          "Declining a level three shrine's offer of 3000 per item keeps the cargo");
    Headless::silence();
    gold = INT_MAX - 8999;
    enterTestSite(seller,location,false);
    check(gold == INT_MAX-8999 && Era::read(Era::CaveGoods,own.id*8) == 3,
          "An overflowing cave sale leaves the treasury and goods untouched");
    gold = 1000;
    enterTestSite(seller,location,false);
    check(Headless::said.empty() && gold == 10000 && !Era::read(Era::CaveGoods,own.id*8),
          "A computer player sells without a question");
    gold = savedGold;
    seller = oldSeller;
    stall = previous;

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
    {
        // 48 wog 1247-1249: HE:A3 takes it from the rival, HE:A# puts it into the backpack.
        const type_artifact held=own.get_artifact(eArtifactSlotMisc1);
        own.remove_artifact(eArtifactSlotMisc1);
        Era::VisitResult loot={0};
        loot.job=3;
        hero full=own;
        for (int item=0;item<HERO_BACKPACK_CAPACITY;++item)
            full.add_to_backpack(eArtifactCentaursAxe,-1);
        visit.human=0;
        check(!Era::caveJob(&full,visit,loot) && rival->IsWieldingArtifact(eArtifactTomeOfAirMagic) &&
              !Era::read(Era::RoguePlans,2*eHeroHalon+1),"a full thief leaves the rival and notice untouched");
        visit.human=1;
        check(Era::caveJob(&own,visit,loot) && own.get_backpack(0).type==eArtifactTomeOfAirMagic &&
              !own.IsWieldingArtifact(eArtifactTomeOfAirMagic) &&
              !rival->IsWieldingArtifact(eArtifactTomeOfAirMagic),"A stolen artifact goes into the backpack");
        own.remove_backpack_artifact(0);
        if (held.type!=eArtifactNone)
            own.equip_artifact(held,eArtifactSlotMisc1);
    }
    Era::caveOffers(visit);
    check(Era::read(Era::RoguePlans,2*eHeroHalon+1)==eArtifactTomeOfAirMagic && visit.thief!=eHeroHalon,
          "An outstanding theft prevents targeting the same hero again");
    {
        // Player 0 hired the rogues against player 5. Player 1 moves next.
        static advManager view;
        advManager* const shown=gpAdvManager;
        gpAdvManager=&view;
        Era::store(Era::RoguePlans,2*eHeroHalon,own.id+1);
        contractTurn(1);
        visit.player=1;
        Era::caveOffers(visit);
        check(Era::read(Era::RoguePlans,2*eHeroHalon+1)==eArtifactTomeOfAirMagic && visit.thief!=eHeroHalon,
              "an intervening turn cannot permit a second theft before the victim learns of the first");
        check(Era::read(Era::RoguePlans,2*eHeroHalon)==own.id+1 && visit.victim!=eHeroHalon,
              "The same victim's ambush still waits for the owner's turn");
        Era::store(Era::RoguePlans,2*eHeroHalon,0);
        contractTurn(5);
        gpAdvManager=shown;
        Era::caveOffers(visit);
        check(!Era::read(Era::RoguePlans,2*eHeroHalon+1) && visit.thief==eHeroHalon &&
              visit.loot==eArtifactSpeculum,"the victim becomes eligible only after the owner's turn begins");
    }
    mine pit;
    memset(&pit,0,sizeof(pit));
    pit.type=GOLD;
    pit.playerOwner=0;
    pit.mapX=3; pit.mapY=2;
    mine other=pit;
    other.mapY=9;
    visit.player=5;
    int pits=gpGame->minePool.size();
    gpGame->minePool.push_back(other);
    gpGame->minePool.push_back(pit);
    Era::caveOffers(visit);
    check(visit.mine==pits && visit.mineOwner==0,"a mine belonging to player zero is eligible");
    Era::store(Era::RobbedMine,0,1);
    Era::caveOffers(visit);
    check(visit.mine<pits,"an outstanding robbery protects player zero too");
    Era::store(Era::RobbedMine,0,0);
    gpGame->minePool[pits].playerOwner=gpGame->minePool[pits+1].playerOwner=1;
    Era::caveOffers(visit);
    check(visit.mine==pits && visit.mineOwner==1,"Rogues offer the last gold mine of the map");
    Era::store(Era::RobbedMine,1,1);
    Era::caveOffers(visit);
    check(visit.mine<pits,"A player loses one mine at a time");
    Era::store(Era::RobbedMine,1,0);
    gpGame->minePool.pop_back();
    gpGame->minePool.pop_back();
    visit.player=0;
    *rival=saved;

    Era::VisitResult choice={0};
    choice.enemy=eCreatureRogue;
    choice.quantity=70;
    choice.severity=3;
    armyGroup guards;
    own.heroArmy.Add(eCreatureLightCrossbowman,3,0);
    TestBattle field;
    combatManager& board=*field.battle;
    board.ArmyGroups[0]=&own.heroArmy;
    board.ArmyGroups[1]=&guards;
    NewmapCell entrance;
    entrance.type=PYRAMID;
    entrance.objectIndex=57;
    entrance.is_trigger=true;
    field.battle->EventCell=&entrance;
    {
        Era::LandmarkBattle scene(own,visit,choice,guards);
        for (int i=0;i<2;++i) {
            const TTerrainType ground = i ? eTerrainSnow : eTerrainGrass;
            entrance.GroundSet=ground;
            field.battle->DetermineCombatTerrain();
            check(field.battle->combatTerrain==eTerrainSubterranean && !field.battle->OnBoats &&
                  entrance.GroundSet==ground,"a cave sets actual combat terrain without editing its map tile");
        }
        const Era::OpeningFormation cave(board,false);
        check(!strcmp(Era::arenaPicture("field"),"CmBkSub.pcx") && Era::skipTactics() && Era::skipMachines() &&
              cave.hex[0]==96 && !cave.hex[1] && cave.hex[2]==88 && cave.hex[13]==146 &&
              guards.numTroops[2]==10 && guards.get_creature_total()==70,"Cave distributes guards by its layout");
        {
            choice.severity=10;
            armyGroup mirror;
            Era::LandmarkBattle reflection(own,visit,choice,mirror);
            board.ArmyGroups[1]=&mirror;
            const Era::OpeningFormation mirrored(board,false);
            check(mirror.numTroops[2]==42 && mirror.numTroops[1]==10 &&
                  mirrored.hex[0]==39 && mirrored.hex[2]==105,"Mirror cave matches occupied army slots");
            board.ArmyGroups[1]=&guards;
        }
        check(Era::OpeningFormation(board,false).hex[0]==96,"Ending a nested fight restores the previous cave");
    }
    field.battle->DetermineCombatTerrain();
    check(field.battle->combatTerrain==eTerrainSnow, "the next battle uses the original ground");
    const Era::OpeningFormation normal(board,false);
    const Era::OpeningFormation bank(board,true);
    check(!strcmp(Era::arenaPicture("field"),"field") && !Era::skipMachines() && !Era::skipTactics() &&
          normal.hex[0]==35 && normal.hex[2]==137,"Cave effects expire when combat ends");
    check(bank.hex[0]==57 && bank.hex[2]==61,"A bank uses occupied ordinal for a sparse attacking army");
}
