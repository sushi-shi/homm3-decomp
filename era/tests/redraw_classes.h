// The adventure map behind successive Advanced Classes messages. Capture
// what its panels read at each redraw without opening the map in the test.
namespace ClassRedraw {
static int bars, lists, screens, beforeBar, beforeList, beforeScreen;
static i32 balance;
static int survivorsShown, movementShown, gauge, primary;

static i32 total()
{
    i32 n=0;
    for (int i=0; i<NUM_RESOURCES; ++i)
        n+=gpCurPlayer->resources[i];
    return n;
}

static void resources()
{
    ++bars;
    balance=total();
    beforeBar=int(Headless::said.size());
}

static void locators()
{
    ++lists;
    hero* who=gpGame->GetHero(eHeroGier);
    survivorsShown=who->heroArmy.numTroops[0];
    gauge=who->currMobility;
    primary=0;
    for (int i=0; i<kNumPrimarySkills; ++i)
        primary+=who->GetPrimarySkill(i);
    beforeList=int(Headless::said.size());
}

static void screen()
{
    ++screens;
    movementShown=gpGame->GetHero(eHeroGier)->currMobility;
    beforeScreen=int(Headless::said.size());
}

// VR:T has an independent seed. Request the movement find on the next step.
static int __cdecl bonus(int low,int high)
{
    check(low==0 && high==925,"Basic Scouting looks for a discovery");
    return 9;
}

static void rewards()
{
    Headless::replace(Era::refreshMapResources,resources);
    Headless::replace(Era::refreshMapLocators,locators);
    Headless::replace(Era::refreshDialog,screen);
    giCurPlayer=giThisGamePos=0;
    gpCurPlayer=&gpGame->player[0];
    gpCurPlayer->isLocal=gpCurPlayer->isHuman=true;
    Era::careerRates();

    // 10204. Aine finds one and level 21 Sephinroth finds three.
    gpGame->day=2;
    gpGame->GetHero(eHeroAine)->playerOwner=0;
    hero* seer=gpGame->GetHero(eHeroSephinroth);
    seer->playerOwner=0;
    seer->Level=21;
    const i32 start=total();
    Era::careerMorning(0);
    check(bars==1 && balance==start+4,"Both specialists finish before the morning resource bar update");
    gpCurPlayer->isLocal=gpCurPlayer->isHuman=false;
    gpGame->day=3;
    Era::careerMorning(0);
    check(bars==1 && total()==start+8,"The computer receives its goods without painting the map");
    gpCurPlayer->isLocal=gpCurPlayer->isHuman=true;

    // 5577, 6556. Estates pays before First Aid shows the survivors.
    hero& leader=*gpGame->GetHero(eHeroGier);
    leader.playerOwner=0;
    leader.Level=50;
    Era::resetCareer(leader.id);
    Era::setRank(&leader,eSecSkillEstates,1);
    Era::setCareerValue(leader.id,Era::ActivePath,6);
    Era::setCareerValue(leader.id,Era::ActiveLevel,4);
    Headless::silence();
    int seed;
    for (seed=0; seed<100; ++seed) {
        SRand(seed);
        if (Random(0,9)<6)
            break;
    }
    const int healed=survivors(leader,true,seed);
    check(bars==2 && beforeBar==1 && balance==start+14 && lists==1 && beforeList==2 &&
          healed>1 && survivorsShown==healed,
          "The Druid sees the Estates find behind First Aid and the healed stack immediately afterwards");

    // 14317 and 19578. The boots affect the movement gauge even when
    // the hero still has points to spend.
    Era::resetCareer(leader.id);
    check(leader.equip_artifact(eArtifactCornucopia,eArtifactSlotAny) &&
          leader.equip_artifact(eArtifactBootsOfPolarity,eArtifactSlotAny),
          "Equip a Cornucopia and the Boots of Polarity");
    hero* sides[2]={&leader,NULL};
    Era::battleOwners(&leader,NULL);
    Headless::silence();
    Era::setPrizes(sides,true,0);
    check(bars==3 && beforeBar==1 && balance==total() && balance>start+14,
          "The Cornucopia updates the resource bar after its own message");
    gpCurPlayer->currHero=leader.id;
    leader.currMobility=200;
    for (seed=0; seed<100; ++seed) {
        SRand(seed);
        if (Random(0,99)<=25)
            break;
    }
    SRand(seed);
    Era::bankPrizes(&leader,true,0);
    check(screens==1 && beforeScreen==2 && movementShown==450,
          "The next dialog sees the movement points from the Boots of Polarity");
    SRand(seed);
    Era::bankPrizes(&leader,false,0);
    check(screens==1 && Headless::said.size()==2 && leader.currMobility==700,
          "A silent battle grants the same movement without a message or redraw");

    // 32725. Draw a primary skill from Goblin Support at grade two.
    Headless::replace(Era::showTexts,goblinWindow);
    Era::setCareerValue(leader.id,Era::MachineUpgrades+4,2);
    // The success roll now precedes the choice of reward.
    seed=goblinSeed(2,16);
    const int oldPrimary=primary;
    Headless::silence();
    SRand(seed);
    rewardHero(leader,Era::FieldSupplies);
    check(lists==2 && beforeList==2 && primary==oldPrimary+1 &&
          unsigned(Headless::firstIcon.resource-RES_PRIMARY_SKILL_ATTACK)<kNumPrimarySkills,
          "The goblin hint and the skill picture close before the new primary skill appears");

    // 3807. Hero movement is still on the old square when the bar changes.
    Headless::replace(Era::randomApart,bonus);
    leader.mapX=14;
    leader.mapY=15;
    leader.mapZ=0;
    type_point step(15,15,0);
    gpGame->get_cell(step)->is_trigger=false;
    gpGame->get_cell(step)->IsBlocked=false;
    static unsigned short seen[36*36];
    unsigned short* surface=mapExtra;
    mapExtra=seen;
    Era::setRank(&leader,eSecSkillScouting,1);
    Headless::silence();
    Era::scoutStep(&leader,step);
    check(lists==3 && beforeList==1 && gauge==1100 && leader.mapX==14,
          "The Scouting find appears on the movement gauge before the step resumes");
    mapExtra=surface;
}
} // namespace ClassRedraw
