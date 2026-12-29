// Real dialogs, state and town inventory. Pin both exposure streams in this
// test process so we can also count the rolls a declined order must avoid.
namespace FixEspionage {
static int face, dice, slots, target;

static int draw(int low, int high)
{
    if (low==1 && high==21) {
        ++dice;
        return face;
    }
    if (low==0 && high==6) {
        ++slots;
        return target;
    }
    return low;
}

// Random uses the game's default calling convention. The separate
// stream also crosses the Luau DLL boundary, which uses __cdecl.
static int __cdecl drawApart(int low, int high)
{
    return draw(low,high);
}

static int field(const hero& h, Era::SpyField field)
{
    return Era::read(Era::SpyRecord,h.id*Era::SpyFieldCount+field);
}

static void reset(int roll=10)
{
    Headless::silence();
    face=roll;
    dice=slots=target=0;
}

// A failed exposure roll removes the spy, so show the first wrong
// result alongside its inputs rather than just the later missing orders.
static bool inspect(hero& agent, Era::TownOutcome& r, int expected)
{
    const int duty=field(agent,Era::Duty), sent=field(agent,Era::Departure);
    reset(10);
    memset(&r,0,sizeof(r));
    bool ok=AssignmentChecks::issue(&agent,Era::Report,0,r);
    if (ok && dice==5 && r.exposure==expected && !r.lost && !r.attempts)
        return true;
    printf("spy %d, player %d, assignment %d sent on %d, day %d, scouting %d, "
           "report %d, rolled %d times at %d, exposure %d expected %d, lost %d, attempts %d, now %d\n",
           int(agent.id),int(agent.playerOwner),duty,sent,int(gpGame->get_current_turn()),
           int(agent.SSLevel[eSecSkillScouting]),int(ok),dice,face,r.exposure,expected,r.lost,
           r.attempts,field(agent,Era::Duty));
    return false;
}

static void orders(int row, int next=-1)
{
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::answers.push_back(row);
    if (next>=0)
        Headless::answers.push_back(next);
}

static void reload()
{
    {
        TGzFile file("spies.gz","wb6");
        check(Era::saveState(&file),"save spy assignments and obsolete shared fields");
    }
    Era::clearState();
    TGzFile file("spies.gz","rb");
    check(Era::loadState(&file),"load spy assignments and obsolete shared fields");
}
}

static void checkFixEspionage()
{
    using namespace FixEspionage;
    const int size=gpGame->townPool.size(), local=giThisGamePos, day=gpGame->day;
    const signed char dead1=gpGame->playerDead[1],dead2=gpGame->playerDead[2];
    gpGame->playerDead[1]=gpGame->playerDead[2]=false;
    gpGame->townPool.resize(size+1);
    town& city=gpGame->townPool[size];
    city.id=size;
    city.townType=eTownTower;
    city.mapX=city.mapY=7;
    city.mapZ=0;
    city.playerOwner=1;
    city.cName="North Hill";
    city.garrisonHero=city.occupyingHero=eHeroNone;
    city.set_mask(0);
    city.mageLevel=0;
    memset(city.townSpells,-1,sizeof(city.townSpells));
    gpGame->day=1;
    giThisGamePos=0;
    unsigned short& bits=*GetMapExtraPtr(7,7,0);
    unsigned short saved=bits;
    bits|=1;

    hero& agent=*gpGame->GetHero(eHeroLoynis);
    hero& sentry=*gpGame->GetHero(eHeroGelu);
    hero& reserve=*gpGame->GetHero(eHeroRion);
    agent.playerOwner=0;
    agent.hero_class=eClassCleric;
    sentry.playerOwner=reserve.playerOwner=1;
    agent.SSLevel[eSecSkillScouting]=sentry.SSLevel[eSecSkillScouting]=
        reserve.SSLevel[eSecSkillScouting]=eMasteryExpert;
    enterLevel(&agent);
    enterLevel(&sentry);
    enterLevel(&reserve);
    int (*gameRoll)(int,int)=Random;
    Headless::replace(gameRoll,draw);
    Headless::replace(Era::randomApart,drawApart);
    reset();
    Headless::answers.push_back(1);
    Headless::lines.push_back(Headless::TypedLine("North Hill",false));
    check(AssignmentChecks::click(&agent) && Headless::lines.empty() && field(agent,Era::Duty)==1,
          "cancel after typing a real town keeps the spy at home");
    reset();
    Headless::answers.push_back(1);
    Headless::lines.push_back(Headless::TypedLine("North Hill"));
    check(AssignmentChecks::click(&agent) && Headless::lines.empty() && field(agent,Era::Duty)==size+2,
          "accepting the same name dispatches the spy");
    check(AssignmentChecks::post(&sentry,size,true) && !AssignmentChecks::post(&reserve,size,true),
          "only one live guard can serve in a friendly town");

    // Simulate obsolete fields in a reference save, including a stale order,
    // a town flag and the last guild, raid, name and treasury.
    Era::store(Era::SpyRecord,0x1000+size,1);
    Era::store(Era::SpyRecord,0x2000,1);
    Era::store(Era::SpyRecord,0x2001,4);
    Era::store(Era::SpyRecord,0x2002,eSpellMagicBolt);
    Era::store(Era::SpyRecord,0x2010+18,eSpellLightningBolt);
    Era::store(Era::SpyRecord,0x2030+6,334455);
    Era::store(Era::SpyRecord,0x2100,'X');
    reload();
    giThisGamePos=1;
    reset();
    check(AssignmentChecks::click(&sentry) && Headless::heard("North Hill"),
          "a reloaded counter-spy names the defended town on the first day");

    gpGame->day=4;
    giThisGamePos=0;
    check(field(agent,Era::Duty)==size+2 && field(agent,Era::Departure)==1 &&
          field(sentry,Era::Duty)==-size-2 && field(sentry,Era::Departure)==1,
          "the reload retained both assignments and the original dispatch day");
    Era::TownOutcome r;
    check(inspect(agent,r,80) && r.resources && !r.attempts,
          "a live guard adds thirty to exposure after reload");
    Era::forgetSpy(sentry.id);
    check(inspect(agent,r,50),"losing the guarding hero removes the bonus despite the old map flag");
    check(AssignmentChecks::post(&reserve,size,true),"the next guard can reserve the vacated post");
    check(inspect(agent,r,50),
          "a reserved counter-spy post starts protecting the town tomorrow");
    Era::releaseCounterSpies(size);
    city.playerOwner=2;
    check(field(reserve,Era::Duty)==1 && inspect(agent,r,50),
          "town capture releases the old counter-spy");
    city.playerOwner=1;
    reload();
    check(inspect(agent,r,50),"recapturing and reloading the town never revives a guard");
    check(AssignmentChecks::post(&reserve,size,true),"the released guard can take a new assignment");
    giThisGamePos=1;
    gpGame->day=5;
    reset();
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(AssignmentChecks::click(&reserve) && field(reserve,Era::Duty)==1,
          "withdrawing a counter-spy releases the assignment");
    giThisGamePos=0;
    city.set_mask(bitNumber[CASTLE_FORT_ID]|bitNumber[CASTLE_CITADEL_ID]|bitNumber[CASTLE_CASTLE_ID]);
    check(inspect(agent,r,65),
          "Castle supersedes its Fort and Citadel prerequisites");
    city.set_mask(bitNumber[MAGE_GUILD_ID]|bitNumber[MAGE_GUILD2_ID]|bitNumber[LIBRARY_ID]);
    city.mageLevel=2;
    city.townSpells[0][0]=eSpellMagicBolt;
    city.townSpells[1][4]=eSpellLightningBolt;
    const char* first=akSpellTraits[eSpellMagicBolt].m_name;
    const char* last=akSpellTraits[eSpellLightningBolt].m_name;
    reset();
    orders(2);
    bool reported=AssignmentChecks::click(&agent);
    if (!reported || !Headless::heard(first) || !Headless::heard(last) ||
        !Headless::heard("{Level} {2} spells: None"))
        for (unsigned page=0; page<Headless::said.size(); ++page)
            printf("spy report page %u: %s\n",page,Headless::said[page].c_str());
    check(reported && Headless::heard(first) && Headless::heard(last) &&
          Headless::heard("{Level} {2} spells: None") && !Headless::heard("334455") &&
          !field(agent,Era::Attempts),"guild levels have independent empty slots and the Library bonus");
    reset(17);
    orders(2);
    check(AssignmentChecks::click(&agent) && Headless::heard("could not learn") &&
          !Headless::heard("wood") && Headless::heard(last) && !field(agent,Era::Attempts),
          "a partial report hides the treasury without hiding the guild");

    reset();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(AssignmentChecks::click(&agent) && field(agent,Era::Duty)==size+2 && !field(agent,Era::Attempts) && !dice,
          "declining orders cannot repeat a previous withdrawal");
    Era::store(Era::SpyRecord,0x2000,4);
    reset();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(AssignmentChecks::click(&agent) && !field(agent,Era::Attempts) && !dice,
          "declining orders cannot repeat a previous theft");
    reset();
    orders(3,10);
    check(AssignmentChecks::click(&agent) && !field(agent,Era::Attempts) && !dice,
          "cancelling theft spends neither an attempt nor a roll");
    reset();
    orders(3,9);
    Headless::lines.push_back(Headless::TypedLine(last,false));
    check(AssignmentChecks::click(&agent) && Headless::lines.empty() && !field(agent,Era::Attempts) &&
          !field(agent,Era::Successes) && !dice,"cancelling a valid spell name stops the theft");
    reset();
    orders(3,9);
    Headless::lines.push_back(Headless::TypedLine("Absent"));
    check(AssignmentChecks::click(&agent) && Headless::heard("wrong spell name") &&
          !field(agent,Era::Attempts) && !dice,"a missing spell in a Library returns one failure");
    city.set_mask(bitNumber[MAGE_GUILD_ID]);
    city.mageLevel=1;
    city.townSpells[0][0]=eSpellNone;
    reset();
    orders(3,9);
    Headless::lines.push_back(Headless::TypedLine(first));
    check(AssignmentChecks::click(&agent) && Headless::heard("wrong spell name") && !dice &&
          !AssignmentChecks::issue(&agent,Era::StealScroll,eSpellLightningBolt,r) && !field(agent,Era::Attempts),
          "an absent level or old menu value cannot supply a guild spell");
    city.mageLevel=2;
    check(!AssignmentChecks::issue(&agent,Era::StealScroll,eSpellLightningBolt,r) && !dice,
          "a normal guild cannot offer the Tower Library bonus slot");

    city.set_mask(bitNumber[MAGE_GUILD_ID]|bitNumber[MAGE_GUILD2_ID]|bitNumber[LIBRARY_ID]);
    int i;
    for (i=0; i<kNumArtifactSlots; ++i)
        if (agent.can_equip_artifact(eArtifactSpellScroll,TArtifactSlot(i)))
            agent.equip_artifact(type_artifact(eSpellMagicBolt),TArtifactSlot(i));
    for (i=0; i<HERO_BACKPACK_CAPACITY; ++i)
        agent.add_to_backpack(eArtifactCentaursAxe,-1);
    reset();
    orders(3,9);
    Headless::lines.push_back(Headless::TypedLine(last));
    check(AssignmentChecks::click(&agent) && Headless::heard("Make room") && !field(agent,Era::Attempts) &&
          !field(agent,Era::Successes) && !dice && agent.get_number_in_backpack(true)==HERO_BACKPACK_CAPACITY,
          "a full inventory prevents a false scroll award before any exposure");
    agent.clearBackpackSlot(0);
    reset();
    orders(3,9);
    Headless::lines.push_back(Headless::TypedLine(last));
    check(AssignmentChecks::click(&agent) && Headless::heard("successfully copies") && dice==5 &&
          field(agent,Era::Attempts)==1 && field(agent,Era::Successes)==1 &&
          agent.get_number_in_backpack(true)==HERO_BACKPACK_CAPACITY &&
          agent.get_backpack(0).spell==eSpellLightningBolt,
          "accepting the last Library slot copies one scroll for one attempt");

    city.population[0]=city.population[2]=2;
    reset();
    orders(4,2);
    check(AssignmentChecks::click(&agent) && !dice && field(agent,Era::Attempts)==1 && city.population[0]==2,
          "confirming the default dwelling choice safely cancels");
    Era::store(Era::SpyRecord,agent.id*Era::SpyFieldCount+Era::Successes,24);
    reset();
    orders(4,2);
    Headless::answers.push_back(3);
    check(AssignmentChecks::click(&agent) && dice==5 && field(agent,Era::Attempts)==2 &&
          Headless::heard("2 monsters of lvl 3") && !city.population[2],
          "a confirmed dwelling raid reports only the two actual losses");
    reset();
    orders(4,3);
    check(AssignmentChecks::click(&agent) && !dice && !slots && field(agent,Era::Attempts)==2,
          "a cancelled raid never repeats the previous dwelling choice");
    city.ownTroops().armies[0]=eCreatureOgreMage;
    city.ownTroops().numTroops[0]=50;
    reset();
    orders(4,1);
    check(AssignmentChecks::click(&agent) && dice==5 && slots==1 && field(agent,Era::Attempts)==3 &&
          city.ownTroops().numTroops[0]==45,"a single garrison raid uses the correct fourth tier");
    city.ownTroops().armies[0]=eCreatureRoc;
    reset();
    check(AssignmentChecks::issue(&agent,Era::GarrisonRaid,0,r) && r.amount==4 && r.left==41,
          "the neighboring fifth tier is harder to assassinate");
    city.ownTroops().armies[1]=eCreatureNone;
    city.ownTroops().numTroops[1]=0;
    target=1;
    check(AssignmentChecks::issue(&agent,Era::GarrisonRaid,0,r) && !r.lost && !r.amount && !r.left &&
          city.ownTroops().numTroops[1]==0,"no phantom defender is created on an empty slot");
    reload();
    check(field(agent,Era::Attempts)==5 && !city.ownTroops().numTroops[1],
          "a state reload preserves the attempts and the unoccupied slot");
    gpGame->day=6;
    reset();
    check(AssignmentChecks::issue(&agent,Era::DwellingRaid,0,r) && r.attempts==1 && r.amount==2 && !city.population[0],
          "the first real raid on another day starts at one attempt");
    gpGame->playerDead[1]=dead1;
    gpGame->playerDead[2]=dead2;
    gpGame->day=day;
    giThisGamePos=local;
    gpGame->townPool.resize(size);
    bits=saved;
    Headless::silence();
}
