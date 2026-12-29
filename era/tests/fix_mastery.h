// The same hero casts from each side. The opposing hero deliberately has
// another Spell Power, even when both heroes know every school.
namespace FixMastery {

static void start(combatManager& b, hero& mage, hero& other, int side)
{
    b.Heroes[side]=&mage;
    b.Heroes[1-side]=&other;
    b.m_hasAngelicAlliance[0]=b.m_hasAngelicAlliance[1]=false;
    b.mainWindow=NULL;
    b.currControl=b.currArmyGroup=ECombatSide(side);
    b.currArmyIndex=0;
    b.autoCombatOn=0;
    b.turn_number=1;
    b.giNextActionGridIndex2=-1;
    Era::clearRounds();
    Era::countRound(b);
    Era::beginHits();
    Era::clearMastery();
    gConfig.QuickCombat=0;
}

static void next(combatManager& b)
{
    ++b.turn_number;
    Era::countRound(b);
    Era::masterRound(b);
}

static void cast(combatManager& b, army& by, army& aim, int spell)
{
    b.currControl=b.currArmyGroup=ECombatSide(by.group);
    b.currArmyIndex=by.index;
    Era::masterOrder(b,&by,COMBAT_ACTION_CAST_SPELL,aim.gridIndex,spell);
}

static void duration(hero& mage, hero& other)
{
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,mage,other,0);
    b.numArmies[0]=3;
    army& first=b.Armies[0][0];
    army& aim=b.Armies[0][1];
    army& old=b.Armies[0][2];
    army& foe=b.Armies[1][0];
    first.Init(eCreaturePikeman,50,&mage,COMBAT_ATTACKER,0,87,0);
    aim.Init(eCreaturePikeman,50,&mage,COMBAT_ATTACKER,1,70,1);
    old.Init(eCreaturePikeman,50,&mage,COMBAT_ATTACKER,2,53,2);
    foe.Init(eCreaturePikeman,50,&other,COMBAT_DEFENDER,0,88,0);
    const int base=aim.sMonInfo.defenseSkill;
    old.SetSpellInfluence(eSpellToughSkin,17,eMasteryExpert,NULL);
    cast(b,first,aim,eSpellToughSkin);
    first.SetSpellInfluence(eSpellToughSkin,17,eMasteryExpert,&mage);
    aim.SetSpellInfluence(eSpellToughSkin,17,eMasteryExpert,&mage);
    const int enchanted=aim.sMonInfo.defenseSkill;
    Era::masterDone(b,0);
    check(first.sMonInfo.defenseSkill==enchanted+5 && aim.sMonInfo.defenseSkill==enchanted+5 &&
          old.sMonInfo.defenseSkill==enchanted,
          "Only stacks receiving this Stone Skin get its first-round bonus");
    {
        Era::BattleStorage inner;
        Era::masterCanceled(first,eSpellToughSkin);
        check(first.sMonInfo.defenseSkill==enchanted+5,
              "A nested fight cannot withdraw the original Stone Skin bonus");
        Era::clearMastery();
    }
    cast(b,foe,aim,eSpellDisruptiveRay);
    Era::masterDone(b,0);
    check(aim.sMonInfo.defenseSkill==base && !aim.spellInfluence[eSpellToughSkin] &&
          first.sMonInfo.defenseSkill==enchanted+5,
          "Disrupting Ray removes the targeted Stone Skin without touching slot zero");
    next(b);
    check(aim.sMonInfo.defenseSkill==base && first.sMonInfo.defenseSkill==enchanted,
          "The next round removes each surviving Stone Skin bonus exactly once");

    const int attack=first.sMonInfo.attackSkill;
    cast(b,first,first,eSpellBloodLust);
    first.SetSpellInfluence(eSpellBloodLust,8,eMasteryExpert,&mage);
    Era::masterDone(b,9);
    check(first.sMonInfo.attackSkill==attack+9,"Bloodlust applies the actual attack of this cast");
    first.CancelIndividualSpell(eSpellBloodLust);
    check(first.sMonInfo.attackSkill==attack,"Canceling Bloodlust withdraws its actual attack early");

    cast(b,first,foe,eSpellWeakness);
    foe.SetSpellInfluence(eSpellWeakness,17,eMasteryExpert,&mage);
    Era::masterDone(b,0);
    b.currControl=b.currArmyGroup=COMBAT_DEFENDER;
    bool blocked=false;
    for (int i=0; i<3; ++i) {
        Era::masterOrder(b,&foe,COMBAT_ACTION_ARMY_MELEE_ATTACK,first.gridIndex,0);
        check(Era::physicalImpact(Era::PhysicalReaction, foe, first, 100, false, false, blocked)==100-4*i,
              "Weakness ages by completed rounds even when its duration differs from Spell Power");
        Era::masterDone(b,0);
        next(b);
    }
    const int speed=first.sMonInfo.speed;
    cast(b,first,first,eSpellTailWind);
    first.SetSpellInfluence(eSpellTailWind,17,eMasteryExpert,&mage);
    const int haste=first.sMonInfo.speed;
    Era::masterDone(b,0);
    check(first.sMonInfo.speed==haste+1,"Haste adds one step for its first round");
    cast(b,foe,first,eSpellMuckAndMire);
    first.SetSpellInfluence(eSpellMuckAndMire,7,eMasteryExpert,&other);
    Era::masterDone(b,0);
    check(first.sMonInfo.speed==speed-1,"Slow removes Haste and its bonus before taking one step");
    first.CancelIndividualSpell(eSpellMuckAndMire);
    next(b);
    check(first.sMonInfo.speed==speed,"An expired Slow gives back one step exactly once");
}

static void cure(hero& mage, hero& other, int side)
{
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,mage,other,side);
    b.numArmies[side]=2;
    army& patient=b.Armies[side][0];
    army& bystander=b.Armies[side][1];
    patient.Init(eCreaturePikeman,100,&mage,ECombatSide(side),0,87,0);
    bystander.Init(eCreaturePikeman,100,&mage,ECombatSide(side),1,70,1);
    bystander.SetSpellInfluence(eSpellBlind,1,eMasteryExpert,&other);
    bystander.CancelIndividualSpell(eSpellBlind);
    patient.SetSpellInfluence(eSpellBlind,5,eMasteryExpert,&other);
    patient.numTroops=1;
    patient.sMonInfo.hitPoints=10;
    cast(b,patient,patient,eSpellCure);
    patient.CancelIndividualSpell(eSpellBlind);
    Era::masterDone(b,0);
    check(patient.numTroops==19 && !patient.residualDamage,
          "Grandmaster Cure restores 180 HP with the casting hero's ten Power from either side");
    check(patient.spellInfluence[eSpellBlind]==1 && patient.spell_level[eSpellBlind]==eMasteryAdvanced &&
          !bystander.spellInfluence[eSpellBlind],
          "Cure weakens only the Expert Blind that it actually removed");
    cast(b,patient,patient,eSpellDispel);
    patient.CancelIndividualSpell(eSpellBlind);
    Era::masterDone(b,0);
    check(!patient.spellInfluence[eSpellBlind],"A second removal ends the remaining Blind");
    Era::masterOrder(b,&patient,COMBAT_ACTION_ARMY_MOVE,70,eSpellCure);
    Era::masterDone(b,0);
    check(!bystander.spellInfluence[eSpellBlind],"A move parameter cannot restore a past Blind");
}

static void morale(hero& mage, hero& other)
{
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,mage,other,1);
    b.numArmies[1]=2;
    army& ally=b.Armies[1][0];
    army& dead=b.Armies[1][1];
    army& foe=b.Armies[0][0];
    ally.Init(eCreaturePikeman,100,&mage,COMBAT_DEFENDER,0,87,0);
    dead.Init(eCreatureSkeleton,20,&mage,COMBAT_DEFENDER,1,70,1);
    foe.Init(eCreaturePikeman,10,&other,COMBAT_ATTACKER,0,88,0);
    b.UpdateArmyLuckAndMorale();
    const int before=ally.GetMorale(false), enemy=foe.GetMorale(false);
    cast(b,ally,foe,eSpellSacredBreath);
    Era::masterDone(b,0);
    cast(b,ally,foe,eSpellDeathRipple);
    Era::masterDone(b,0);
    for (int i=0; i<3; ++i) {
        Era::masterOrder(b,&ally,COMBAT_ACTION_ARMY_MOVE,ally.gridIndex,0);
        Era::masterDone(b,0);
        b.UpdateArmyLuckAndMorale();
        check(ally.GetMorale(false)==before+1 && foe.GetMorale(false)==enemy-1 && !dead.GetMorale(false),
              "Destroy Undead and Death Ripple change living morale once across repeated actions");
    }
    next(b);
    check(ally.GetMorale(false)==before && foe.GetMorale(false)==enemy,
          "The next round restores both sides' morale");
}

static void earthquake(hero& mage, hero& other, int side)
{
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,other,mage,side);
    army& ally=b.Armies[side][0];
    army& enemy=b.Armies[1-side][0];
    ally.Init(eCreatureLightCrossbowman,20,&other,ECombatSide(side),0,87,0);
    enemy.Init(eCreatureLightCrossbowman,20,&mage,ECombatSide(1-side),0,88,0);
    ally.sMonInfo.numShots=enemy.sMonInfo.numShots=9;
    // 20 is below the 50-Power chance, above the 10-Power one.
    int seed;
    for (seed=0; seed<5000; ++seed) {
        SRand(seed);
        if (SRandom(0,99)==20 && SRandom(0,1))
            break;
    }
    cast(b,ally,enemy,eSpellEarthquake);
    SRand(seed);
    Era::masterDone(b,0);
    check(enemy.spellInfluence[eSpellParalyze]==1 && enemy.sMonInfo.numShots==6 &&
          !ally.spellInfluence[eSpellParalyze] && ally.sMonInfo.numShots==9,
          "Earthquake uses its caster's Power and shakes only the opposing army");
}

static void leech(hero& mage, hero& other)
{
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,mage,other,1);
    army& caster=b.Armies[1][0];
    army& servant=b.Armies[1][12];
    army& victim=b.Armies[0][0];
    caster.Init(eCreatureSkeleton,10,&mage,COMBAT_DEFENDER,0,70,0);
    servant.Init(eCreatureSkeleton,10,&mage,COMBAT_DEFENDER,12,87,1);
    victim.Init(eCreaturePikeman,10,&other,COMBAT_ATTACKER,0,88,0);
    victim.sMonInfo.hitPoints=servant.sMonInfo.hitPoints=10;
    b.numArmies[1]=13;
    for (int i=1; i<12; ++i)
        b.Armies[1][i].numTroops=0;
    servant.numTroops=0;
    cast(b,caster,servant,eSpellAnimateDead);
    Era::masterDone(b,0); // No recipient on the first attempt.
    cast(b,caster,servant,eSpellAnimateDead);
    servant.numTroops=2;
    servant.residualDamage=3;
    Era::masterDone(b,0);
    b.currArmyIndex=12;
    Era::masterOrder(b,&servant,COMBAT_ACTION_ARMY_MELEE_ATTACK,victim.gridIndex,0);
    bool blocked=false;
    Era::physicalImpact(Era::PhysicalReaction, servant, victim, 100, false, false, blocked);
    check(servant.numTroops==5 && servant.residualDamage==8,
          "A late defender raised from zero leeches 25 HP on an exact Grandmaster kill");
}

static void response(hero& mage, hero& other, int side)
{
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,mage,other,side);
    army& gnoll=b.Armies[side][0];
    army& actor=b.Armies[1-side][0];
    gnoll.Init(eCreatureGnollMarauder,20,&mage,ECombatSide(side),0,87,0);
    actor.Init(eCreaturePikeman,50,&other,ECombatSide(1-side),0,88,0);
    cast(b,gnoll,gnoll,eSpellCounterstroke);
    gnoll.SetSpellInfluence(eSpellCounterstroke,5,eMasteryExpert,&mage);
    Era::masterDone(b,0);
    b.currArmyGroup=b.currControl=ECombatSide(1-side);
    Era::masterOrder(b,&actor,COMBAT_ACTION_ARMY_MELEE_ATTACK,gnoll.gridIndex,0);
    Era::aimAt(&actor);
    bool blocked=false;
    check(Era::physicalImpact(Era::PhysicalReaction, gnoll, actor, 100, false, false, blocked)==100,
          "The Gnoll Marauders' first strike gets no Counterstrike damage");
    {
        const Era::Answer answer(gnoll);
        const Era::StrikeFrame frame(&gnoll,&actor,false,Era::StrikeCounter,1);
        check(Era::physicalImpact(Era::PhysicalReaction, gnoll, actor, 100, false, false, blocked)==123,
              "Counterstrike increases a Grandmaster's actual retaliation on either side");
        actor.SetSpellInfluence(eSpellFrenzy,2,eMasteryExpert,&other);
        int seed;
        for (seed=0; seed<1000; ++seed) {
            SRand(seed);
            if (Random(0,99)<40)
                break;
        }
        SRand(seed);
        check(Era::physicalImpact(Era::PhysicalReaction, gnoll, actor, 100, false, false, blocked)==0 && blocked,
              "Frenzy can dodge the real retaliation");
    }
}

static void hypnosis(hero& mage, hero& other, int side)
{
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,mage,other,side);
    const ECombatSide enemy=ECombatSide(1-side);
    b.currArmyGroup=enemy;
    b.numArmies[enemy]=2;
    army& actor=b.Armies[enemy][0];
    army& victim=b.Armies[enemy][1];
    actor.Init(eCreaturePikeman,1,&other,enemy,0,87,0);
    victim.Init(eCreaturePikeman,50,&other,enemy,1,88,1);
    Era::setRank(&other,eSecSkillSchoolOfAirMagic,3);
    mage.SetPrimarySkill(ePriSkillPower,60);
    actor.SetSpellInfluence(eSpellHypnotize,3,eMasteryExpert,&mage);
    Era::masterOrder(b,&actor,COMBAT_ACTION_ARMY_MELEE_ATTACK,victim.gridIndex,0);
    Era::aimAt(&victim);
    int damage,killed;
    actor.DamageEnemy(&victim,&damage,&killed,false);
    check(damage>0 && victim.get_spell_time(eSpellBlind)==2 && victim.spell_level[eSpellBlind]==eMasteryExpert,
          "Hypnotize uses its controller's Air Magic and blinds the survivor after the hit");
    mage.SetPrimarySkill(ePriSkillPower,10);
    Era::setRank(&other,eSecSkillSchoolOfAirMagic,5);
}

static void walls(hero& mage, hero& other)
{
    combatManager::TObstacleInfo shape={0};
    shape.numSquares=2;
    shape.sOffsets[1]=1;
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,mage,other,0);
    army& caster=b.Armies[0][0];
    army& late=b.Armies[0][12];
    army& right=b.Armies[1][7];
    army& wide=b.Armies[1][9];
    army& fire=b.Armies[1][0];
    caster.Init(eCreaturePikeman,5,&mage,COMBAT_ATTACKER,0,88,0);
    late.Init(eCreaturePikeman,5,&mage,COMBAT_ATTACKER,12,93,1);
    right.Init(eCreaturePikeman,5,&other,COMBAT_DEFENDER,7,96,0);
    wide.Init(eCreatureGoldDragon,5,&other,COMBAT_DEFENDER,9,80,1);
    fire.Init(eCreaturePikeman,5,&other,COMBAT_DEFENDER,0,110,2);
    b.numArmies[0]=13;
    b.numArmies[1]=10;
    for (int side=0; side<2; ++side)
        for (int slot=0; slot<b.numArmies[side]; ++slot) {
            army& a=b.Armies[side][slot];
            if (a.armyType==eCreatureNone)
                a.numTroops=0;
            else
                a.origHitPoints=a.sMonInfo.hitPoints=11;
        }
    b.gAdjacentIndex[93][COMBAT_DIRECTION_EAST]=94;
    b.gAdjacentIndex[93][COMBAT_DIRECTION_NORTHEAST]=77;
    b.gAdjacentIndex[96][COMBAT_DIRECTION_WEST]=95;
    b.gAdjacentIndex[wide.get_second_grid_index()][COMBAT_DIRECTION_SOUTHWEST]=95;
    b.gAdjacentIndex[110][COMBAT_DIRECTION_EAST]=111;
    b.cell[111].attributes|=hexcell::IS_FIREWALL;
    const int damage=wide.sMonInfo.damageHighBound;
    combatManager::TObstacle field={0};
    field.info=&shape;
    const int first=int(b.Obstacles.size());
    for (int i=0; i<2; ++i) {
        field.grid_index=i ? 76 : 94;
        Era::masterOrder(b,&caster,COMBAT_ACTION_CAST_SPELL,field.grid_index,eSpellStoneWall);
        b.Obstacles.push_back(field);
        b.PlaceObstacle(field,first+i,field.grid_index,hexcell::IS_STONEWALL | hexcell::IS_BLOCKED);
        Era::masterDone(b,0);
    }
    check(late.sMonInfo.hitPoints==17 && right.sMonInfo.hitPoints==17 && wide.sMonInfo.hitPoints==17 &&
          wide.sMonInfo.damageHighBound==damage+wide.sMonInfo.level+2 && fire.sMonInfo.hitPoints==11,
          "Overlapping Force Fields help both sides and wide or late troops once, Fire Wall never does");
    b.gAdjacentIndex[96][COMBAT_DIRECTION_WEST]=-1;
    ++right.origHitPoints;
    Era::masterOrder(b,&caster,0,-1,0);
    Era::masterDone(b,0);
    check(right.sMonInfo.hitPoints==12 && late.sMonInfo.hitPoints==17,
          "A defender leaving a Force Field keeps unrelated hit point changes");
    b.RemoveObstacle(first);
    check(late.sMonInfo.hitPoints==17 && wide.sMonInfo.hitPoints==11 && wide.sMonInfo.damageHighBound==damage,
          "Removing a Force Field restores only stacks outside all remaining fields");
    b.RemoveObstacle(first+1);
    check(late.sMonInfo.hitPoints==11,"The last Force Field expires immediately");
}

// Keep the engine's AddArmy path. The headless fixture only skips loading
// sprites and the fizzle that would immediately follow it.
struct NoSprites {
    void load() { gConfig.QuickCombat=1; }
};

static void martyr(hero& mage, hero& other, bool full)
{
    TestBattle match;
    combatManager& b=*match.battle;
    start(b,mage,other,1);
    b.numArmies[full ? 1 : 0]=combatManager::MAX_COMBAT_ARMIES;
    if (!full)
        b.numArmies[1]=3;
    army& recipient=b.Armies[1][0];
    army& donor=b.Armies[1][1];
    army& past=b.Armies[1][2];
    recipient.Init(eCreaturePikeman,10,&mage,COMBAT_DEFENDER,0,70,0);
    donor.Init(eCreaturePikeman,12,&mage,COMBAT_DEFENDER,1,87,1);
    past.Init(eCreaturePikeman,8,&mage,COMBAT_DEFENDER,2,53,2);
    past.numTroops=0;
    past.sMonInfo.attributes|=creatureSacrificed;
    b.cell[53].armyGroup=-1;
    b.giNextActionGridIndex2=donor.gridIndex;
    cast(b,recipient,recipient,eSpellSacrifice);
    donor.numTroops=0;
    donor.sMonInfo.attributes|=creatureSacrificed;
    b.cell[87].armyGroup=-1;
    Era::masterDone(b,0);
    army* raised=b.cell[87].get_army();
    check(!b.cell[53].HasArmy() && (full ? !raised && b.numArmies[0]==1 :
          raised && raised->group==COMBAT_DEFENDER && raised->numTroops==1 &&
          raised->sMonInfo.hitPoints==4*donor.sMonInfo.hitPoints && b.numArmies[1]==4),
          "Sacrifice revives only this donor and never transfers a defender's martyr to the attacker");
}

} // namespace FixMastery

static void checkFixMastery()
{
    Era::careerRates();
    hero& mage=*gpGame->GetHero(eHeroAdela);
    hero& other=*gpGame->GetHero(eHeroCuthbert);
    mage.initialize(eHeroAdela);
    other.initialize(eHeroCuthbert);
    mage.playerOwner=0;
    other.playerOwner=5;
    gpGame->player[0].isHuman=gpGame->player[5].isHuman=true;
    Era::resetCareer(mage.id);
    Era::resetCareer(other.id);
    for (int school=14; school<=17; ++school) {
        Era::setRank(&mage,school,5);
        Era::setRank(&other,school,5);
    }
    mage.SetPrimarySkill(ePriSkillPower,10);
    other.SetPrimarySkill(ePriSkillPower,50);
    FixMastery::duration(mage,other);
    FixMastery::morale(mage,other);
    for (int side=0; side<2; ++side) {
        FixMastery::cure(mage,other,side);
        FixMastery::earthquake(mage,other,side);
        FixMastery::response(mage,other,side);
        FixMastery::hypnosis(mage,other,side);
    }
    FixMastery::leech(mage,other);
    FixMastery::walls(mage,other);
    replaceMember(&army::LoadResources,&FixMastery::NoSprites::load);
    FixMastery::martyr(mage,other,false);
    FixMastery::martyr(mage,other,true);
}
