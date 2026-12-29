// Both heroes have buffs on every possible draw. Their original slots,
// chosen sides and spell ranks must survive a save and the replay loop.
static void checkDruidMemory()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero commanders[2];
    hero* owners[]={&commanders[0],&commanders[1]};
    b.currControl=COMBAT_ATTACKER;
    b.bSpellsCast[0]=b.bSpellsCast[1]=0;
    int side,i;
    for (side=0; side<2; ++side) {
        hero& h=commanders[side];
        h.initialize(side ? eHeroGem : eHeroGier);
        h.playerOwner=side ? 5 : 0;
        h.heroArmy.Initialize();
        h.heroArmy.Add(eCreaturePikeman,8,0);
        Era::setCareerValue(h.id,Era::ActivePath,6);
        Era::setCareerValue(h.id,Era::ActiveLevel,4);
        b.Heroes[side]=&h;
        b.numArmies[side]=8;
        for (i=0; i<8; ++i)
            b.Armies[side][i].Init(eCreaturePikeman,1,&h,ECombatSide(side),i,18+14*side+17*i,0);
    }
    Era::castField(b);
    Era::recallMagic(b);
    for (side=0; side<2; ++side)
        for (i=0; i<8; ++i)
            b.Armies[side][i].SetSpellInfluence(side ? eSpellShield : eSpellTailWind,4,eMasteryAdvanced,NULL);
    Era::clearCasts();
    Era::rememberMagic(owners);
    int slots[2];
    for (side=0; side<2; ++side)
        slots[side]=Era::careerValue(owners[side]->id,Era::DruidRecord)>>4;
    check(slots[0] && slots[1],"The attacking and defending Druids both record a selection");
    {
        TGzFile save("druid-memory.gz","wb6");
        check(Era::saveState(&save),"Save both Druid selections");
    }
    for (side=0; side<2; ++side)
        Era::setCareerValue(owners[side]->id,Era::DruidRecord,0);
    {
        TGzFile save("druid-memory.gz","rb");
        check(Era::loadState(&save),"Read both Druid selections");
    }
    DeleteFileA("druid-memory.gz");
    {
        Era::Rematch repeat(owners[0],&owners[0]->heroArmy,5,NULL,owners[1],&owners[1]->heroArmy);
        for (int attempt=0; attempt<2; ++attempt) {
            if (attempt) {
                Era::answerResults(Era::FightAgain);
                check(repeat.again(),"Replay with both Druid selections");
                gConfig.QuickCombat=1;
            }
            for (side=0; side<2; ++side)
                for (i=0; i<8; ++i)
                    b.Armies[side][i].InitClean();
            Era::castField(b);
            Era::recallMagic(b,attempt!=0);
            for (side=0; side<2; ++side) {
                check(!Era::careerValue(owners[side]->id,Era::DruidRecord),"Druid selections are consumed once");
                for (i=0; i<8; ++i) {
                    army& a=b.Armies[side][i];
                    if (attempt)
                        a.DecrementSpellRounds();
                    const int turns=slots[side] & (1<<i) ? 2 : 0;
                    check(a.get_spell_time(side ? eSpellShield : eSpellTailWind)==turns &&
                          !a.get_spell_time(side ? eSpellTailWind : eSpellShield),
                          "Each side carries its own spells for two playable rounds with or without tactics");
                }
            }
            Era::clearCasts();
        }
    }
    // Before the per-hero mask a defending hero shared the global draws.
    int first=0;
    while (first<7 && !(slots[1] & (1<<first)))
        ++first;
    for (i=0; i<3; ++i)
        Era::store(Era::DruidDraw,i,21+first);
    Era::setCareerValue(owners[1]->id,Era::DruidRecord,2);
    b.Heroes[0]=owners[1];
    b.Heroes[1]=NULL;
    army& old=b.Armies[0][first];
    old.InitClean();
    Era::castField(b);
    Era::recallMagic(b);
    check(old.get_spell_time(eSpellShield)==2,"A pre-upgrade defense record still works on attack");
    Era::clearCasts();
    for (side=0; side<2; ++side)
        Era::resetCareer(owners[side]->id);
}

static void checkCasterSheet()
{
    hero mage;
    mage.initialize(eHeroGier);
    mage.playerOwner=0;
    mage.SSLevel[eSecSkillSorcery]=eMasteryExpert;
    mage.SSLevel[eSecSkillSchoolOfFireMagic]=eMasteryNone;
    const TSpellTraits& spell=akSpellTraits[eSpellSlayer];
    const char* text=spell.m_description[0];
    const int cost=spell.m_manaCost[0];
    Era::bookOpened(mage,false,MAGIC_TERRAIN_INVALID);
    check(spell.m_description[0]!=text && spell.m_manaCost[0]==cost+3,
          "Opening the book gives Slayer this hero's price and text");
    Era::bookClosed();
    check(spell.m_description[0]==text && spell.m_manaCost[0]==cost,
          "A shrine after the book sees the original description and cost");

    TestBattle match;
    combatManager& b=*match.battle;
    b.Heroes[0]=&mage;
    b.numArmies[0]=b.numArmies[1]=0;
    b.bSpellsCast[0]=b.bSpellsCast[1]=0;
    b.currArmyGroup=b.currControl=COMBAT_ATTACKER;
    Era::castField(b);
    Era::castTurn(b);
    check(spell.m_description[0]!=text && spell.m_manaCost[0]==cost+3,
          "The first stack uses its hero's sheet");
    b.currArmyGroup=b.currControl=COMBAT_DEFENDER;
    Era::castTurn(b);
    check(spell.m_description[0]==text && spell.m_manaCost[0]==cost,
          "A neutral stack never inherits the preceding caster's sheet");
    Era::clearCasts();
}

static void checkScopedSpellValues()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero lead,priest;
    lead.initialize(eHeroGier);
    priest.initialize(eHeroCuthbert);
    lead.playerOwner=priest.playerOwner=0;
    b.Heroes[0]=&lead;
    b.Heroes[1]=&priest;
    b.IsHuman[0]=b.IsHuman[1]=true;
    b.bSpellsCast[0]=b.bSpellsCast[1]=0;
    b.numArmies[0]=b.numArmies[1]=0;
    b.currControl=b.currArmyGroup=COMBAT_DEFENDER;
    b.autoCombatOn=0;
    b.mainWindow=NULL;
    const int old=Era::read(Era::CurrentMagicWeek,0);
    Era::store(Era::CurrentMagicWeek,0,0);
    check(priest.equip_artifact(eArtifactPendantOfDeath,eArtifactSlotNeck) &&
          priest.equip_artifact(eArtifactShieldOfTheYawningDead,eArtifactSlotLeftHand) &&
          priest.equip_artifact(eArtifactSkullHelmet,eArtifactSlotHead) &&
          priest.equip_artifact(eArtifactRibCage,eArtifactSlotTorso) &&
          priest.equip_artifact(eArtifactBlackshardOfTheDeadKnight,eArtifactSlotRightHand),
          "Only the defender wears five pieces of the Dark Priest set");
    const TSpellTraits& animate=akSpellTraits[eSpellAnimateDead];
    const TSpellTraits& haste=akSpellTraits[eSpellTailWind];
    const int speed=haste.m_mastery_bonus[eMasteryNone];
    const int drift=kNumSpells*4+1;
    Era::store(Era::SpellDrift,drift,-1);
    Era::store(Era::CastPending,0,eSpellTailWind);
    Era::castField(b);
    check(animate.m_power_factor==45,"Old saves cannot import a rounded spell bonus");
    for (int i=0; i<2; ++i) {
        b.currControl=COMBAT_DEFENDER;
        Era::castBegin(b,eSpellAnimateDead,-1);
        check(animate.m_power_factor==67,"Animate Dead gets the defending priest's bonus");
        b.currControl=COMBAT_ATTACKER;
        Era::castEnd(b);
        check(animate.m_power_factor==45,"Changing players restores the exact power after a rounded bonus");
        Era::castBegin(b,eSpellAnimateDead,-1);
        check(animate.m_power_factor==45,"The opposing hero cannot borrow the defender's set");
        Era::castEnd(b);
    }
    b.currControl=COMBAT_DEFENDER;
    Era::castBegin(b,eSpellAnimateDead,-1);
    Era::castBegin(b,eSpellTailWind,-1);
    check(animate.m_power_factor==45,"Replacing an interrupted cast restores its original row");
    Era::castEnd(b);
    Era::castBegin(b,eSpellAnimateDead,-1);
    Era::castOver(b);
    check(animate.m_power_factor==45,"Even a winning spell returns its temporary power");

    b.currControl=b.currArmyGroup=COMBAT_ATTACKER;
    lead.SetPrimarySkill(ePriSkillPower,34);
    lead.SetPrimarySkill(ePriSkillKnowledge,10);
    lead.SSLevel[eSecSkillSchoolOfAirMagic]=eMasteryNone;
    lead.mana=100;
    Era::setCareerValue(lead.id,Era::ActivePath,2);
    Era::setCareerValue(lead.id,Era::ActiveLevel,5);
    Era::castField(b);
    Era::castBegin(b,eSpellTailWind,-1);
    check(haste.m_mastery_bonus[0]>speed,"A Grandmaster above the mana threshold strengthens Haste");
    lead.mana=50;
    Era::castEnd(b);
    check(haste.m_mastery_bonus[0]==speed,"Spending mana does not leave a scaling bonus behind");
    Era::clearCasts();
    Era::resetCareer(lead.id);
    Era::store(Era::SpellDrift,drift,0);
    Era::store(Era::CastPending,0,0);
    Era::store(Era::CurrentMagicWeek,0,old);
}

static void checkWeekTargets()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero leaders[2];
    b.IsHuman[0]=true;
    b.IsHuman[1]=false;
    b.currControl=b.currArmyGroup=COMBAT_DEFENDER;
    b.currArmyIndex=0;
    b.mainWindow=NULL;
    b.autoCombatOn=0;
    b.bSpellsCast[0]=b.bSpellsCast[1]=0;
    int side,i;
    for (side=0; side<2; ++side) {
        hero& h=leaders[side];
        h.initialize(side ? eHeroCuthbert : eHeroGier);
        h.playerOwner=b.iPlayer[side]=side ? 5 : 0;
        h.clear_spellbook();
        b.Heroes[side]=&h;
        b.numArmies[side]=21;
        for (i=0; i<21; ++i) {
            const int hex=18+side*9+i%6+17*(i/6);
            b.Armies[side][i].Init(eCreaturePikeman,1,&h,ECombatSide(side),i,hex,0);
        }
    }
    const int old=Era::read(Era::CurrentMagicWeek,0);
    const SpellID opening[]={eSpellBless,eSpellBloodLust,eSpellToughSkin};
    for (int week=31; week<=33; ++week) {
        Era::store(Era::CurrentMagicWeek,0,week);
        Era::castField(b);
        for (side=0; side<2; ++side)
            for (i=0; i<21; ++i)
                check(b.Armies[side][i].get_spell_time(opening[week-31])==99,
                      "Opening spells reach all 21 live slots on both sides");
        Era::castOver(b);
    }
    army& last=b.Armies[1][20];
    const int speed=last.sMonInfo.speed;
    Era::store(Era::CurrentMagicWeek,0,30);
    Era::castField(b);
    for (int turn=0; turn<2; ++turn) {
        Era::castBegin(b,eSpellTailWind,last.gridIndex);
        Era::castEnd(b);
        check(last.sMonInfo.speed==speed+1,"The last defending stack gets exactly one Week of Haste bonus");
    }
    Era::castOver(b);
    b.currControl=b.currArmyGroup=COMBAT_ATTACKER;
    Era::store(Era::CurrentMagicWeek,0,29);
    Era::castField(b);
    Era::castBegin(b,eSpellMuckAndMire,last.gridIndex);
    Era::castEnd(b);
    check(last.sMonInfo.speed==speed,"Week of Slow still reaches the final defender");
    Era::castOver(b);

    // School weeks cannot be rolled, but a save can already contain one.
    Era::store(Era::CurrentMagicWeek,0,23);
    leaders[0].AddSpell(eSpellFireWall);
    leaders[1].AddSpell(eSpellLandMine);
    Era::castField(b);
    Era::castVisible(b);
    check(leaders[0].SpellIsAvailable(eSpellLandMine) && !leaders[0].is_in_spellbook(eSpellLandMine) &&
          leaders[1].SpellIsAvailable(eSpellFireWall) && !leaders[1].is_in_spellbook(eSpellFireWall),
          "A saved school week lends spells without teaching them");
    leaders[0].AddSpell(eSpellBloodLust);
    Era::castOver(b);
    check(leaders[0].SpellIsAvailable(eSpellFireWall) && !leaders[0].SpellIsAvailable(eSpellLandMine) &&
          leaders[1].SpellIsAvailable(eSpellLandMine) && !leaders[1].SpellIsAvailable(eSpellFireWall) &&
          leaders[0].SpellIsAvailable(eSpellBloodLust) && !leaders[1].SpellIsAvailable(eSpellBloodLust),
          "Each side keeps only its own spells including those learned in combat");
    Era::store(Era::CurrentMagicWeek,0,old);
    Era::clearCasts();

    for (side=0; side<2; ++side) {
        hero& home=leaders[side];
        army& ally=b.Armies[side][20];
        army* victim=&b.Armies[side][0];
        Era::setRank(&home,eSecSkillSchoolOfWaterMagic,4);
        // An AI may evaluate the opposite side's spell while it still owns the turn.
        b.currControl=ECombatSide(side);
        const float before=Era::spellGuard(b,1-side,victim,eSpellMagicBolt,1.0f);
        ally.spellInfluence[eSpellAntiMagic]=2;
        const float covered=Era::spellGuard(b,1-side,victim,eSpellMagicBolt,1.0f);
        check(int((before-covered)*100+0.5f)==15 &&
              Era::spellGuard(b,side,victim,eSpellMagicBolt,1.0f)==1.0f,
              "Anti-Magic in slot 21 protects every ally from the proposed enemy caster only");
        ally.numTroops=0;
        check(Era::spellGuard(b,1-side,victim,eSpellMagicBolt,1.0f)==before,
              "A fallen stack with turns left cannot sustain Anti-Magic for its allies");
        ally.numTroops=1;
        ally.spellInfluence[eSpellAntiMagic]=0;
        Era::resetCareer(home.id);
    }
}

// The action's extra argument can be a hex, even when it happens to be
// the number of a damage spell. A failed opener leaves no triple damage.
static void checkCastImpacts()
{
    TestBattle match;
    combatManager& b=*match.battle;
    hero lead,guard;
    lead.initialize(eHeroGier);
    guard.initialize(eHeroCuthbert);
    lead.playerOwner=b.iPlayer[0]=0;
    guard.playerOwner=b.iPlayer[1]=5;
    b.Heroes[0]=&lead;
    b.Heroes[1]=&guard;
    b.currControl=b.currArmyGroup=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    b.bSpellsCast[0]=b.bSpellsCast[1]=0;
    b.autoCombatOn=0;
    b.mainWindow=NULL;
    lead.clear_spellbook();
    if (!lead.IsWieldingArtifact(eArtifactSpellbook))
        check(lead.equip_artifact(eArtifactSpellbook,eArtifactSlotSpellbook),"The Battlemage has an empty spellbook");
    check(guard.equip_artifact(eArtifactQuietEyeOfTheDragon,eArtifactSlotRightRing),"The defending hero wears one dragon ring");
    Era::setCareerValue(lead.id,Era::ActivePath,3);
    Era::setCareerValue(lead.id,Era::ActiveLevel,4);
    Era::DamageTeam team;
    Era::snapshotDamageTeam(team, 0);
    check(team.leader.hero == lead.id && team.career.path == 3 && team.career.level == 4 &&
          team.power == lead.GetPrimarySkill(ePriSkillPower) && team.maximum == Era::spellLimit(&lead),
          "A damage listener sees the acting side's effective career and projected Power");
    Era::snapshotDamageTeam(team, 1);
    check(team.leader.hero == guard.id && team.leader.worn[eArtifactSlotRightRing] == eArtifactQuietEyeOfTheDragon,
          "The other side keeps its own physical equipment");
    Era::snapshotDamageTeam(team, -1);
    check(team.leader.hero == -1 && team.leader.worn[eArtifactSlotRightRing] == -1 && !team.career.path,
          "An absent damage participant retains no hero or equipment");
    army& actor=b.Armies[0][0];
    army& target=b.Armies[1][0];
    actor.Init(eCreaturePikeman,50,&lead,COMBAT_ATTACKER,0,52,0);
    target.Init(eCreaturePikeman,50,&guard,COMBAT_DEFENDER,0,55,0);
    const int old=Era::read(Era::CurrentMagicWeek,0);
    Era::store(Era::CurrentMagicWeek,0,0);
    Era::beginHits();
    Era::castField(b);
    gConfig.QuickCombat=0;
    b.giNextAction=COMBAT_ACTION_ARMY_MELEE_ATTACK;
    b.giNextActionGridIndex=target.gridIndex;
    Era::battlemageCast(b,0);
    const int stops[]={10,11,25,26};
    for (int i=0; i<4; ++i) {
        b.giNextActionExtra=stops[i];
        Era::Cast cast(&lead,eSpellMagicBolt);
        check(Era::spellImpact(b,target,eSpellMagicBolt,120,120,true)==70 &&
              Era::spellImpact(b,actor,eSpellMagicBolt,120,120,true)==120,
              "The victim's dragon ring stops 50 at every destination, even after an empty opening draw");
    }

    gConfig.QuickCombat=1;
    army& controlled=b.Armies[1][1];
    b.numArmies[1]=2;
    controlled.Init(eCreatureCommanderDefender,1,&guard,COMBAT_DEFENDER,1,57,0);
    controlled.spellInfluence[eSpellHypnotize]=3;
    b.currArmyGroup=COMBAT_DEFENDER;
    b.currArmyIndex=1;
    b.currControl=controlled.get_controlling_side();
    b.giNextAction=COMBAT_ACTION_ARMY_CAST_SPELL;
    b.giNextActionExtra=eSpellSpontaneousCombustion;
    lead.mana=guard.mana=100;
    Era::Cast cast(NULL,eSpellSpontaneousCombustion);
    b.ModifySpellDamage(120,eSpellSpontaneousCombustion,NULL,NULL,&target,combatManager::EstimateDamage);
    check(lead.mana==100 && guard.mana==100,"A commander preview spends neither hero's mana");
    b.ModifySpellDamage(120,eSpellSpontaneousCombustion,NULL,NULL,&target,combatManager::SilentDamage);
    const int paid=lead.mana;
    b.ModifySpellDamage(120,eSpellSpontaneousCombustion,NULL,NULL,&actor,combatManager::SilentDamage);
    check(paid<100 && lead.mana==paid && guard.mana==100,"Orrin pays once for the commander's spell under his control");
    Era::clearCasts();
    Era::resetCareer(lead.id);
    Era::store(Era::CurrentMagicWeek,0,old);
}

static void checkResistanceSummary()
{
    TestBattle context;
    combatManager& b=*context.battle;
    hero lead,guard;
    lead.initialize(eHeroGier);
    guard.initialize(eHeroCuthbert);
    lead.playerOwner=b.iPlayer[0]=0;
    guard.playerOwner=b.iPlayer[1]=5;
    b.Heroes[0]=&lead;
    b.Heroes[1]=&guard;
    b.currControl=b.currArmyGroup=COMBAT_ATTACKER;
    b.currArmyIndex=0;
    b.bSpellsCast[0]=b.bSpellsCast[1]=0;
    b.giNextAction=COMBAT_ACTION_CAST_SPELL;
    army& actor=b.Armies[0][0];
    army& enemy=b.Armies[1][0];
    actor.Init(eCreaturePikeman,5,&lead,COMBAT_ATTACKER,0,87,0);
    enemy.Init(eCreatureBlackDragon,1,&guard,COMBAT_DEFENDER,0,95,0);
    const int old=Era::read(Era::SpellWard,0);
    Era::store(Era::SpellWard,0,73);
    Era::castField(b);
    b.SpellCastWorkChance(eSpellMagicBolt,0,&enemy,false,true,combatManager::eCasterHero);
    Headless::silence();
    check(Era::castSummary(b) && Headless::heard("{No hostile cast yet}") &&
          !Headless::heard("73%") && Era::read(Era::SpellWard,0)==73,
          "The first spellbook summary ignores old saves and AI estimates");

    check(!b.SpellCastWorks(eSpellMagicBolt,0,&enemy,false,combatManager::eCasterHero),
          "An immune enemy stops the first hostile spell");
    enemy.Init(eCreaturePikeman,5,&guard,COMBAT_DEFENDER,0,95,0);
    b.SpellCastWorkChance(eSpellMagicBolt,0,&enemy,false,true,combatManager::eCasterHero);
    b.SpellCastWorks(eSpellBless,0,&actor,false,combatManager::eCasterHero);
    Headless::silence();
    check(Era::castSummary(b) && Headless::heard("Effective Enemy Magic Res: {100%}"),
          "A later preview and a friendly cast leave the last enemy resistance intact");
    b.currControl=COMBAT_DEFENDER;
    Headless::silence();
    check(Era::castSummary(b) && Headless::heard("{No hostile cast yet}"),
          "The opposing side starts with its own empty resistance history");
    b.SpellCastWorks(eSpellMagicBolt,1,&actor,false,combatManager::eCasterHero);
    Headless::silence();
    check(Era::castSummary(b) && !Headless::heard("{No hostile cast yet}"),
          "An actual hostile cast records resistance for its caster");
    b.currControl=COMBAT_ATTACKER;
    Headless::silence();
    check(Era::castSummary(b) && Headless::heard("Effective Enemy Magic Res: {100%}"),
          "The attacker's last enemy resistance survives the other side's cast");
    Era::castField(b);
    Headless::silence();
    check(Era::castSummary(b) && Headless::heard("{No hostile cast yet}") &&
          Era::read(Era::SpellWard,0)==73, "The next attempt starts clean without editing the saved field");
    Era::clearCasts();
    Era::store(Era::SpellWard,0,old);
}

// Advanced Classes and WoG 74 share the spell book but only WoG quotes
// and collects the adventure price.
static void checkFixCasting()
{
    checkCasterSheet();
    checkDruidMemory();
    checkWeekTargets();
    checkScopedSpellValues();
    checkCastImpacts();
    checkResistanceSummary();
    hero who;
    who.initialize(eHeroGier);
    who.playerOwner=0;
    who.mapX=who.mapY=12;
    who.mapZ=0;
    who.SetPrimarySkill(ePriSkillPower,5);
    who.SetPrimarySkill(ePriSkillKnowledge,50);
    who.equip_artifact(eArtifactSpellbook,eArtifactSlotSpellbook);
    const int schools[]={eSecSkillSchoolOfFireMagic,eSecSkillSchoolOfEarthMagic,
                         eSecSkillSchoolOfWaterMagic,eSecSkillSchoolOfAirMagic};
    for (int i=0; i<4; ++i) {
        const SpellID spell=SpellID(eSpellSummonFireElemental+i);
        who.AddSpell(spell);
        for (int rank=0; rank<=3; ++rank) {
            who.SSLevel[schools[i]]=rank;
            who.heroArmy.Initialize();
            who.mana=500;
            const int cost=akSpellTraits[spell].m_manaCost[rank];
            Era::store(Era::SummonedWeek,who.id,0);
            Era::bookOpened(who,false,MAGIC_TERRAIN_INVALID);
            check(Era::spellQuote(who,spell,NULL,MAGIC_TERRAIN_INVALID,true).cost==10*cost &&
                  Era::spellQuote(who,spell,NULL,MAGIC_TERRAIN_INVALID,false).cost==cost,
                  "Only the adventure book quotes ten times the elemental cost");
            Era::bookClosed();
            check(akSpellTraits[spell].m_manaCost[rank]==cost && cost>0 &&
                  who.mana==500 && !Era::read(Era::SummonedWeek,who.id),
                  "Closing the book does not pay for a summon or alter its combat cost");
            check(Era::castAdventureSpell(&who,spell,false) && who.mana==500-10*cost &&
                  who.heroArmy.HasCreatures() && Era::read(Era::SummonedWeek,who.id),
                  "Every school pays the quoted adventure cost even without a magic skill");
            if (i==0 && rank<=1)
                check(who.mana==(rank ? 340 : 350),"Fire costs 150 untrained and 160 with Basic magic");
            check(Era::castAdventureSpell(&who,spell,false) && who.mana==500-10*cost,
                  "An already spent weekly summon takes no more mana");
        }
    }
    Era::store(Era::SummonedWeek,who.id,0);
    who.SSLevel[eSecSkillSorcery]=eMasteryExpert;
    who.SSLevel[eSecSkillSchoolOfFireMagic]=eMasteryNone;
    who.heroArmy.Initialize();
    who.mana=500;
    const SpellID fire=eSpellSummonFireElemental;
    const int normal=who.GetManaCost(fire,NULL,MAGIC_TERRAIN_INVALID);
    Era::bookOpened(who,false,MAGIC_TERRAIN_INVALID);
    const int quoted=Era::spellQuote(who,fire,NULL,MAGIC_TERRAIN_INVALID,true).cost;
    Era::bookClosed();
    check(quoted==(normal+3)*10 && Era::summonPrice(who,fire,MAGIC_TERRAIN_INVALID)==normal+3 &&
          Era::castAdventureSpell(&who,fire,false) && who.mana==500-quoted,
          "The adventure quote and charge include the same Sorcery rank exactly once");
    Era::store(Era::SummonedWeek,who.id,0);
    who.remove_artifact(eArtifactSlotSpellbook);
    who.clear_spellbook();
    who.heroArmy.Initialize();
    who.mana=500;
    Era::castAdventureSpell(&who,-1,false);
    check(!who.heroArmy.HasCreatures() && who.mana==500 && !Era::read(Era::SummonedWeek,who.id),
          "The adventure summon leaves a hero without a spellbook or available spells alone");
}
