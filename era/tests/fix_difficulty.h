// Human AI corrections on the complete native callback path.
static void checkDemonFarm()
{
    gpGame->player[5].isHuman = false;
    gpGame->playerDead[5] = false;
    const THeroID heroes[] = {eHeroRyland, eHeroRion};
    for (int i = 0; i < 2; ++i) {
        hero* h = gpGame->GetHero(heroes[i]);
        h->initialize(heroes[i]);
        h->playerOwner = 5;
        armyGroup& troops = h->heroArmy;
        troops.Initialize();
        troops.Add(eCreaturePitFoe,1,0);
        troops.Add(eCreatureBriarTreefolk,1,1);
        for (int j = 2; j < 7; ++j)
            troops.Add(eCreatureArchangel,2,j);
        armyGroup enemy;
        enemy.Initialize();
        enemy.Add(eCreaturePikeman,3,0);
        Era::ComputerBattle notes;
        for (int pits = 1; pits <= 2; ++pits) {
            troops.numTroops[0] = pits;
            notes.begin(h,&troops,NULL,&enemy);
            notes.recover(h,NULL,false);
            const bool paid = i==1 && pits==2;
            check(troops.armies[1]==(paid ? eCreatureSingleHornedDemon : eCreatureBriarTreefolk) &&
                  troops.numTroops[1]==1 && troops.get_creature_total(eCreatureArchangel)==10 &&
                  troops.get_creature_total(eCreatureSingleHornedDemon)==int(paid),
                  "Only two Pit Lords with a non-specialist can exchange one Soldier for one Demon");
        }
        h->playerOwner = -1;
    }
}

static hero* transferHero(THeroID id, int level, int x)
{
    hero* h = gpGame->GetHero(id);
    h->initialize(id);
    h->playerOwner = 5;
    h->Level = level;
    h->mapX = x;
    h->mapY = 3;
    h->mapZ = 0;
    h->heroArmy.Initialize();
    return h;
}

static void checkAITroopTransfers()
{
    const int mode = Era::moduleSetting("ai_troops") & 3;
    playerData& p = gpGame->player[5];
    p.isHuman = false;
    gpGame->playerDead[5] = false;
    gpGame->month = gpGame->week = 1;
    gpGame->day = 5;
    hero* lead = transferHero(eHeroGem,40,4);
    hero* donor = transferHero(eHeroAdela,1,6);
    armyGroup& dest = lead->heroArmy;
    armyGroup& src = donor->heroArmy;
    TCreatureTypeTraits& halberdier = Era::creatureTable[eCreatureHalberdier];
    const TCreatureTypeTraits& pikeman = Era::creatureTable[eCreaturePikeman];
    const TCreatureTypeTraits saved = halberdier;
    halberdier.cost[WOOD] = pikeman.cost[WOOD]+1;
    halberdier.cost[GOLD] = pikeman.cost[GOLD]+15;
    for (int direction=0;direction<2;++direction) {
        const int promoted = direction ? 5 : 3;
        for (int shortage=0;shortage<2;++shortage) {
            src.Initialize();
            dest.Initialize();
            src.Add(direction ? eCreatureHalberdier : eCreaturePikeman,4,0);
            dest.Add(direction ? eCreaturePikeman : eCreatureHalberdier,5,0);
            Era::setTraining(src,0,500);
            Era::setTraining(dest,0,100);
            Era::store(Era::StackBanner,donor->id*7,1);
            Era::store(Era::BannerCount,donor->id*7,1);
            p.resources[WOOD] = promoted;
            p.resources[ORE] = 9;
            p.resources[GOLD] = 15*promoted-shortage;
            runAITurn(5,false);
            const bool paid = mode==2 && !shortage;
            const bool join = mode==1 || paid;
            const int upgraded = join ? 8 : direction ? 3 : 5;
            check(dest.get_creature_total(eCreatureHalberdier)==upgraded &&
                  dest.get_creature_total(eCreaturePikeman)==8-upgraded &&
                  src.get_creature_total()==1 &&
                  src.armies[0]==(direction ? eCreatureHalberdier : eCreaturePikeman),
                  "Both upgrade directions respect the selected mode and the donor's basic survivor");
            check(p.resources[WOOD]==(paid ? 0 : promoted) && p.resources[ORE]==9 &&
                  p.resources[GOLD]==(paid ? 0 : 15*promoted-shortage),
                  "Pay only for promoted creatures or leave every resource untouched on a shortage");
            int maximum = 0;
            check(Era::training(src,0,maximum)==500 && Era::read(Era::BannerCount,donor->id*7)==1 &&
                  Era::training(dest,0,maximum)==(join ? 250 : 100) &&
                  (join || Era::training(dest,1,maximum)==500),
                  "The one survivor keeps its banner and XP, and the receiving stack gets weighted XP");
        }
    }
    halberdier = saved;

    // The active player's native threat checker has already counted any
    // enemy that could reach and take this town.
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.playerOwner = 5;
    city.ownTroops().Initialize();
    city.ownTroops().Add(eCreaturePikeman,11,0);
    dest.Initialize();
    dest.Add(eCreaturePikeman,7,0);
    for (int visit=0;visit<3;++visit) {
        gpGame->week = visit+1;
        gpGame->day = visit==2 ? 6 : 5;
        city.threatening_heroes = visit==0 ? 1 : 0;
        Era::aiVisit(lead,&city);
        runAITurn(5,true);
        check(Era::read(Era::AIUnsafe,0)==(visit==2 ? 0 : gpGame->get_current_turn()) &&
              city.ownTroops().numTroops[0]==(visit==2 ? 1 : 11) &&
              dest.numTroops[0]==(visit==2 ? 17 : 7),
              "A threatened town renews its reserve on day seven and releases troops after eight quiet days");
    }
    city.ownTroops().numTroops[0] = 10;
    Era::aiVisit(lead,&city);
    city.playerOwner = 0;
    runAITurn(5,true);
    check(city.ownTroops().numTroops[0]==10 && dest.numTroops[0]==17 && !Era::read(Era::AITownVisit,0),
          "A town captured after the visit never sends its new owner's troops");
    gpGame->townPool.clear();
}

static void checkHiddenDonors()
{
    gpGame->player[0].isHuman = true;
    gpGame->player[5].isHuman = false;
    gpGame->playerDead[0] = gpGame->playerDead[5] = false;
    gpGame->month = gpGame->week = 1;
    gpGame->day = 5;
    hero* first = transferHero(eHeroGem,60,4);
    hero* second = transferHero(eHeroAdela,30,6);
    hero* third = transferHero(eHeroRion,1,8);
    first->heroArmy.Add(eCreaturePikeman,50,0);
    second->heroArmy.Add(eCreaturePikeman,3,0);
    third->heroArmy.Add(eCreaturePikeman,10,0);
    unsigned short& leader = *GetMapExtraPtr(4,3,0);
    unsigned short& deputy = *GetMapExtraPtr(6,3,0);
    unsigned short& source = *GetMapExtraPtr(8,3,0);
    leader = 1;
    deputy = source = 0;
    runAITurn(5,false);
    check(first->heroArmy.get_creature_total()==50 && second->heroArmy.get_creature_total()==12 &&
          third->heroArmy.get_creature_total()==1,
          "The hidden second hero gets nine troops when a person can see the best hero");
    deputy = 1;
    third->heroArmy.numTroops[0] = 10;
    runAITurn(5,false);
    check(first->heroArmy.get_creature_total()==50 && second->heroArmy.get_creature_total()==12 &&
          third->heroArmy.get_creature_total()==10, "Two visible recipients cause no donations or free troops");

    {
        TGzFile save("ai-roster.gz","wb6");
        check(Era::saveState(&save),"Save the owner with the three ranked heroes");
    }
    Era::store(Era::AIRoster,1,0);
    {
        TGzFile save("ai-roster.gz","rb");
        check(Era::loadState(&save) && Era::read(Era::AIRoster,1)==6,
              "Loading restores the original roster color");
    }
    // A stale second entry cannot grant a garrison visit or skill
    // replacement to a different owner.
    gpGame->player[4].isHuman = false;
    gpGame->playerDead[4] = false;
    second->playerOwner = 4;
    third->playerOwner = -1;
    town own;
    own.id = 0;
    own.playerOwner = 4;
    Era::aiVisit(second,&own);
    check(!Era::read(Era::AITownVisit,0), "Another owner cannot reuse a saved second place");
    Era::store(Era::AIRoster,1,0);
    Era::aiVisit(second,&own);
    check(!Era::read(Era::AITownVisit,0), "An older roster uses the color of the first live hero");
    runAITurn(5,false);
    check(Era::read(Era::AIRoster,0)==1 && !Era::read(Era::AIRoster,5),
          "A one-hero morning clears the previous second place");
    first->playerOwner = -1;
    hero* early = transferHero(eHeroGier, 1, 4);
    hero* late = transferHero(eHeroRislav, 1, 6);
    for (int skill = 0; skill < 4; ++skill) {
        early->SetPrimarySkill(skill, 2);
        late->SetPrimarySkill(skill, 2);
    }
    gpGame->player[5].numHeroes = 1;
    gpGame->player[5].heroes[0] = eHeroGier;
    check(early->equip_artifact(eArtifactSwordOfHellfire, eArtifactSlotRightHand),
          "Give the first tied candidate a stronger weapon");
    runAITurn(5,false);
    check(Era::read(Era::AIRoster,0)==2 && Era::read(Era::AIRoster,3)==eHeroRislav &&
          Era::read(Era::AIRoster,5)==eHeroGier &&
          Era::read(Era::AIRoster,4)==16 && Era::read(Era::AIRoster,6)==16 &&
          early->IsWieldingArtifact(eArtifactSwordOfHellfire),
          "A tie on bare stats favors the later hero even outside the mobile list and restores the weapon");
    early->playerOwner = late->playerOwner = -1;
    first->playerOwner = 5;
    check(Era::beginScenario(true,"wog_options 385\n"), "Disable Human AI");
    TGzFile save("ai-roster.gz","rb");
    check(Era::loadState(&save), "Read the old roster outside Human AI");
    own.playerOwner = 5;
    Era::aiVisit(first,&own);
    check(!Era::read(Era::AITownVisit,0), "A saved ranking cannot activate disabled Human AI");
}

static int wornScroll(hero* h, SpellID spell)
{
    int count = 0;
    for (int i=0;i<kNumArtifactSlots;++i) {
        const type_artifact& a=h->get_artifact(TArtifactSlot(i));
        if (a.type==eArtifactSpellScroll && a.spell==spell) ++count;
    }
    return count;
}

static void checkAIEquipment()
{
    const int player=giCurPlayer;
    playerData* current=gpCurPlayer;
    gpGame->player[5].isHuman=false;
    gpGame->playerDead[5]=false;
    firstDay();
    giCurPlayer=5;
    gpCurPlayer=&gpGame->player[5];
    hero* lead=transferHero(eHeroGem,50,4);
    hero* next=transferHero(eHeroAdela,1,6);
    Era::store(Era::AIRoster,0,2);
    Era::store(Era::AIRoster,1,6);
    Era::store(Era::AIRoster,3,lead->id);
    Era::store(Era::AIRoster,5,next->id);
    check(lead->equip_artifact(eArtifactSwordOfHellfire,eArtifactSlotRightHand) &&
          lead->add_to_backpack(eArtifactSwordOfHellfire) &&
          next->equip_artifact(eArtifactCentaursAxe,eArtifactSlotRightHand),
          "Prepare an upgrade for the second hero");
    for (int i=0;i<HERO_BACKPACK_CAPACITY;++i)
        next->add_to_backpack(eArtifactBirdOfPerception);
    Era::aiGear(lead);
    check(Era::artifactCopies(lead,eArtifactSwordOfHellfire,false)==2 &&
          next->IsWieldingArtifact(eArtifactCentaursAxe) &&
          next->get_number_in_backpack(true)==HERO_BACKPACK_CAPACITY,
          "A full pack leaves the recipient's weapon on and the spare with the donor");
    next->clearBackpackSlot(0);
    Era::aiGear(lead);
    check(Era::artifactCopies(lead,eArtifactSwordOfHellfire,false)==1 &&
          next->IsWieldingArtifact(eArtifactSwordOfHellfire) &&
          Era::artifactCopies(next,eArtifactCentaursAxe,false)==1 &&
          next->get_number_in_backpack(true)==HERO_BACKPACK_CAPACITY,
          "One free place holds the old weapon and both swords survive");

    // Fill every miscellaneous slot. A different scroll can replace the
    // weakest item. A second copy of Fly cannot.
    giCurPlayer=0;
    gpCurPlayer=&gpGame->player[0];
    lead=transferHero(eHeroGem,50,4);
    next->playerOwner=-1;
    check(lead->equip_artifact(type_artifact(eSpellFlight),eArtifactSlotMisc1),
          "Equip an initial Fly scroll");
    while (lead->can_equip_artifact(eArtifactShacklesOfWar,eArtifactSlotAny))
        if (!lead->equip_artifact(eArtifactShacklesOfWar,eArtifactSlotAny)) break;
    check(!lead->can_equip_artifact(eArtifactSpellScroll,eArtifactSlotAny) &&
          lead->add_to_backpack(type_artifact(eSpellFlight)) &&
          lead->add_to_backpack(type_artifact(eSpellPortal)),
          "Both travel scrolls need an occupied slot");
    Era::aiGear(lead);
    check(!wornScroll(lead,eSpellPortal), "Travel scrolls have no value in battle");
    Era::aiBattleOver(lead,false);
    runAITurn(5,false);
    check(wornScroll(lead,eSpellFlight)==1 && wornScroll(lead,eSpellPortal)==1,
          "The modifier distinguishes Town Portal from a second Fly scroll");

    const THeroID heroes[]={eHeroKyrre,eHeroClancy,eHeroSeptienna};
    for (int k=0;k<3;++k) {
        hero* h=transferHero(heroes[k],19,k+2);
        h->SetPrimarySkill(ePriSkillKnowledge,10);
        h->SetSS(eSecSkillIntelligence,eMasteryAdvanced);
        check(akHeroSpecificAbilities[h->id].m_subject==24,"All three specialties share the number 24");
        for (int level=19;level<=20;++level) {
            h->Level=level;
            h->mana=0;
            runAITurn(5,true);
            const int expected=k==0 ? (level==19 ? 197 : 200) : 150;
            check(h->mana==expected && h->mana==h->GetMaxMana(),
                  "Only the Intelligence specialist improves the skill contribution before and at level twenty");
        }
        h->playerOwner=-1;
    }
    giCurPlayer=player;
    gpCurPlayer=current;
}

static void checkDifficultyOutfits()
{
    gpGame->player[5].isHuman=false;
    gpGame->playerDead[5]=false;
    gpGame->month=gpGame->week=gpGame->day=1;
    hero* h=transferHero(eHeroGem,10,5);
    check(h->equip_artifact(eArtifactCentaursAxe,eArtifactSlotRightHand) &&
          h->equip_artifact(eArtifactCloverOfFortune,eArtifactSlotMisc1) &&
          h->equip_artifact(eArtifactCloverOfFortune,eArtifactSlotMisc2) &&
          h->equip_artifact(eArtifactInexhaustableCartOfOre,eArtifactSlotMisc3),
          "Equip a spare Clover and an idle resource cart");
    h->add_to_backpack(eArtifactSwordOfHellfire);
    h->add_to_backpack(eArtifactCentaursAxe);
    while (h->add_to_backpack(eArtifactBirdOfPerception)) {}
    runRivalTurn(0);
    check(h->IsWieldingArtifact(eArtifactSwordOfHellfire) &&
          Era::artifactCopies(h,eArtifactCentaursAxe,false)==2 &&
          Era::artifactCopies(h,eArtifactCloverOfFortune,true)==2 &&
          h->IsWieldingArtifact(eArtifactInexhaustableCartOfOre),
          "The new sword frees room for the old axe without deleting any other full-pack items");
    h->clearBackpackSlot(2);
    h->clearBackpackSlot(3);
    gpGame->day=2;
    runRivalTurn(0);
    check(Era::artifactCopies(h,eArtifactCloverOfFortune,true)==1 &&
          Era::artifactCopies(h,eArtifactCloverOfFortune,false)==2 &&
          !h->IsWieldingArtifact(eArtifactInexhaustableCartOfOre) &&
          Era::artifactCopies(h,eArtifactInexhaustableCartOfOre,false)==1,
          "An idle cart and a duplicate Clover go into the two available slots");
}

static void checkBetterHeroes()
{
    startingPlayers();
    firstDay();
    playerData& p=gpGame->player[5];
    gpGame->townPool.resize(1);
    town& city=gpGame->townPool[0];
    city.mapX=10; city.mapY=3; city.mapZ=0;
    city.id=0; city.playerOwner=5;
    city.occupyingHero=city.garrisonHero=eHeroNone;
    NewmapCell* gate=gpGame->get_cell(city.get_location());
    const NewmapCell saved=*gate;
    gate->type=TOWN;
    gate->is_trigger=1;
    gate->extraInfo=0;
    const THeroID starters[]={eHeroGier,eHeroCuthbert,eHeroAlagar};
    const THeroID pool[]={eHeroMephala,eHeroRyland,eHeroThorgrim,eHeroIvor};
    int i;
    for (i=0;i<32;++i) {
        gpGame->heroAllocInfo[i]=hero::HERO_AVAILABILITY_FREE;
        gpGame->m_heroPoolMap[i].reset();
    }
    for (i=0;i<4;++i) {
        hero* h=gpGame->GetHero(pool[i]);
        h->heroArmy.Initialize();
        h->heroArmy.Add(eCreaturePikeman,12,0);
        if (i!=1) gpGame->m_heroPoolMap[h->id].set(5);
    }
    gpGame->player[0].recruits[0]=eHeroMephala;
    gpGame->heroAllocInfo[eHeroThorgrim]=hero::HERO_AVAILABILITY_PRISON;
    p.numHeroes=3;
    for (i=0;i<3;++i) {
        hero* h=transferHero(starters[i],1,8+i);
        p.heroes[i]=h->id;
        gpGame->heroAllocInfo[h->id]=5;
        gpGame->m_heroPoolMap[h->id].set(5);
        h->heroArmy.Add(eCreaturePikeman,12,0);
        h->obscure_cell();
    }
    p.currHero=eHeroAlagar;
    Era::TurnOrder preserved(Era::TurnPhaseStarting,0,true);
    check(preserved.finish() && city.occupyingHero==eHeroAlagar, "Without replacement, a weak hero keeps the town gate");
    check(Era::beginScenario(false,"human_ai 2\ndifficulty_ai 16\ndifficulty_neutrals 1\n"),
          "Enable first-day hero selection and opening armies");
    Era::startMemory();
    gpGame->day=2;
    Era::TurnOrder later(Era::TurnPhaseStarting,0,true);
    check(later.finish() && city.occupyingHero==eHeroAlagar, "Hero replacement runs on the first day only");
    gpGame->day=1;
    Era::newDay();
    Era::startTurn(0);
    check(gpGame->GetHero(eHeroIvor)->heroArmy.numTroops[0]==42,
          "Opening troops go to the replacement even when a human moves first");
    check(p.numHeroes==3 && p.FindHero(eHeroGier)>=0 && p.FindHero(eHeroCuthbert)>=0 &&
          p.FindHero(eHeroIvor)>=0 && p.currHero==eHeroIvor && p.FindHero(eHeroAlagar)<0,
          "Continue past a good hero and a weak hero with no eligible replacement");
    check(city.occupyingHero==eHeroIvor && gate->GetHeroId()==eHeroIvor &&
          gpGame->GetHeroId(city.get_location())==eHeroIvor &&
          gpGame->GetHero(eHeroIvor)->playerOwner==5 && gpGame->GetHero(eHeroIvor)->obscures_town(),
          "The same-town replacement owns the gate and respects taverns, prisons and map restrictions");
    check(gpGame->heroAllocInfo[eHeroAlagar]==hero::HERO_AVAILABILITY_FREE &&
          gpGame->m_heroPoolMap[eHeroAlagar][5] && gpGame->GetHero(eHeroAlagar)->playerOwner==NO_PLAYER,
          "Replacing a hero does not ban future hiring");
    for (i=0;i<3;++i) gpGame->GetHero(p.heroes[i])->restore_cell();
    *gate=saved;
    gpGame->townPool.clear();
}

static void checkAIGrowth()
{
    startingPlayers();
    firstDay();
    gpGame->player[1].isHuman=true;
    gpGame->playerDead[1]=false;
    NewmapCell* pikemen=gpGame->get_cell(type_point(5,6,0));
    NewmapCell* angels=gpGame->get_cell(type_point(6,6,0));
    NewmapCell* capped=gpGame->get_cell(type_point(7,6,0));
    const NewmapCell before=*pikemen, high=*angels, large=*capped;
    pikemen->type=MONSTER;
    pikemen->is_trigger=1;
    pikemen->objectIndex=eCreaturePikeman;
    pikemen->extraInfo=0;
    pikemen->monster_info.qty=100;
    *angels=*pikemen;
    angels->objectIndex=eCreatureAngel;
    *capped=*pikemen;
    capped->monster_info.qty=3999;
    gpGame->week=2;
    runAITurn(0,false);
    check(pikemen->monster_info.qty==100,"Zero neutral growth leaves stacks alone");

    const std::string path=std::string(Era::profileDirectory())+"\\AMER_HumanAI.ini";
    check(WritePrivateProfileStringA("Settings","Handicap_NeutralGrowth","25",path.c_str())!=0,
          "Set a quarter of weekly growth");
    const char* scripts="human_ai 0\nai_handicaps 1\n";
    check(Era::beginScenario(false,scripts), "Enable the weekly neutral handicap");
    Era::startMemory();
    gpGame->week=1;
    runAITurn(0,false);
    {
        TGzFile save("ai-growth.gz","wb6");
        check(Era::read(Era::AIGrowthWeek,0)==0 && Era::saveState(&save),
              "Week one has no grant record, like a save from before the correction");
    }
    {
        TGzFile save("ai-growth.gz","rb");
        check(Era::beginScenario(true,scripts) && Era::loadState(&save) &&
              Era::read(Era::AIGrowthWeek,0)==0, "Load a map without a saved grant");
    }
    gpGame->week=2;
    runAITurn(5,false);
    runAITurn(1,false);
    runAITurn(0,true);
    check(pikemen->monster_info.qty==100, "Skip week one, computers, the other human and evening");
    runAITurn(0,false);
    check(pikemen->monster_info.qty==103 && angels->monster_info.qty==100 && capped->monster_info.qty==4000,
          "The first human grows fourteen by a quarter, respects the high tier and caps large stacks");
    {
        TGzFile save("ai-growth.gz","wb6");
        check(Era::saveState(&save), "Save after the first human's weekly grant");
    }
    {
        TGzFile save("ai-growth.gz","rb");
        check(Era::beginScenario(true,scripts) && Era::loadState(&save),
              "Restore the neutral growth week");
    }
    gpGame->playerDead[0]=true;
    runAITurn(1,false);
    gpGame->week=3;
    gpGame->day=2;
    runAITurn(1,false);
    check(pikemen->monster_info.qty==103, "A new first human, reload or Tuesday cannot duplicate growth");
    gpGame->month=2; gpGame->week=gpGame->day=1;
    runAITurn(1,false);
    check(pikemen->monster_info.qty==106 && angels->monster_info.qty==101,
          "Week five adds at least one creature for the first living human");
    {
        TGzFile save("ai-growth.gz","rb");
        check(Era::beginScenario(true,"human_ai 0\n") && Era::loadState(&save) &&
              Era::read(Era::AIGrowthWeek,0)==2,
              "Load a grant and keep the handicap INI with the module disabled");
    }
    gpGame->week=2;
    runAITurn(1,false);
    check(pikemen->monster_info.qty==106 && angels->monster_info.qty==101,
          "The INI cannot enable a disabled handicap module");
    check(DeleteFileA(path.c_str())!=0, "Remove temporary handicap settings");
    *pikemen=before;
    *angels=high;
    *capped=large;
}

static void checkOpeningAid()
{
    startingPlayers();
    firstDay();
    hero* lead=transferHero(eHeroGem,1,7);
    gpGame->townPool.resize(3);
    const int modes[]={1,2,4,64,8};
    const char* scripts="difficulty_ai 16\ndifficulty_guards 8\ndifficulty_neutrals 1\n";
    NewmapCell* tile=gpGame->get_cell(type_point(5,6,0));
    const NewmapCell saved=*tile;
    tile->type=MONSTER;
    tile->is_trigger=1;
    tile->objectIndex=eCreaturePikeman;
    tile->extraInfo=0;
    tile->monster_info.disposition=4;
    for (int mode=0;mode<5;++mode) {
        check(Era::beginScenario(false,scripts), "Open the map with early AI compensation");
        Era::startMemory();
        for (int i=0;i<3;++i) {
            town& city=gpGame->townPool[i];
            city.id=i;
            city.playerOwner=5;
            city.townType=eTownCastle;
            city.set_mask(i ? bitNumber[DWELLING_0_ID] | (i==2 ? bitNumber[DWELLING_0_UPG_ID] : 0) : 0);
            memset(city.population,0,sizeof(city.population));
        }
        lead->heroArmy.Initialize();
        lead->heroArmy.Add(eCreaturePikeman,12,0);
        tile->monster_info.qty=10;
        Era::store(Era::ChallengeChoice,1,modes[mode]+1);
        Era::challengeDay();
        runRivalTurn(0);
        const bool doubled=modes[mode]==8;
        check(lead->heroArmy.numTroops[0]==(doubled ? 117 : 42) &&
              tile->monster_info.qty==(doubled ? 20 : 10),
              "Only double stacks add another 75 initial creatures per low-tier AI stack");
        const int recruits=doubled ? 95 : 45;
        check(!gpGame->townPool[0].population[0] && gpGame->townPool[1].population[0]==recruits &&
              !gpGame->townPool[1].population[kNumCreatureTypesPerTown] &&
              !gpGame->townPool[2].population[0] &&
              gpGame->townPool[2].population[kNumCreatureTypesPerTown]==recruits,
              "Grant opening recruits to the best built dwelling only");
    }
    Era::store(Era::ChallengeChoice,15,37+1);
    {
        TGzFile save("double-stacks.gz","wb6");
        check(Era::saveState(&save), "Save a map after doubling its stacks");
    }
    const std::string path=std::string(Era::profileDirectory())+"\\difficulty mod.ini";
    FILE* ini=fopen(path.c_str(),"wb");
    check(ini!=NULL,"Create new-map preferences for double stacks");
    if (ini) {
        fputs("[main]\r\nAI=16\r\nGuards=8\r\nNeutrals=1\r\nReward=12\r\n"
              "LauncherAI=16\r\nLauncherGuards=8\r\nLauncherNeutrals=1\r\n",ini);
        fclose(ini);
        TGzFile save("double-stacks.gz","rb");
        check(Era::beginScenario(true,scripts) && Era::loadState(&save), "Resume after doubling");
        Era::loadOptions();
        Era::Challenge choice={0};
        Era::challenge(choice);
        check(choice.guards==0 && choice.reward==37 && choice.doubled,
              "A saved map keeps the consumed option and its reward weight");
        gpGame->week=2;
        Era::TurnOrder nextMonday(Era::TurnPhaseBegin,0,true);
        check(nextMonday.before(1299), "Run the second week's opening seat");
        check(tile->monster_info.qty==20, "Monday after load cannot double the same armies again");
        // An older map can still have the one-time choice armed on a later Monday.
        Era::store(Era::ChallengeChoice,1,1+8+1);
        Era::TurnOrder lateSeat(Era::TurnPhaseBegin,5,false);
        check(lateSeat.before(1299) && tile->monster_info.qty==20,
              "Another player's turn cannot consume the map-wide choice");
        Era::TurnOrder earlySeat(Era::TurnPhaseBegin,5,true);
        check(earlySeat.before(1299), "The computer can open a later week");
        Era::challenge(choice);
        check(tile->monster_info.qty==42 && choice.guards==1 && choice.reward==37,
              "Apply regular growth before doubling and keep the weekly option and reward");
        check(DeleteFileA(path.c_str())!=0, "Remove the temporary new-map preferences");
    }
    *tile=saved;
    gpGame->townPool.clear();
}

static void checkRivalProgress()
{
    // A new scenario clears the previous map's actors. Reopen their
    // memory as game::start_map does, even when reusing the same test map.
    startingPlayers();
    firstDay();
    int distances[4];
    int i;
    for (i=0;i<4;++i)
        distances[i]=akSpellTraits[eSpellDimensionWalk].m_mastery_bonus[i];
    check(Era::beginScenario(false,"difficulty_ai 64\n"), "Disable Dimension Door during computer turns");
    Era::startMemory();
    runRivalTurn(5);
    for (i=0;i<4;++i)
        check(!akSpellTraits[eSpellDimensionWalk].m_mastery_bonus[i], "Disable every mastery for this computer");
    check(Era::beginScenario(false,"difficulty_guards 0\n"), "Start another map without rival rules");
    for (i=0;i<4;++i)
        check(akSpellTraits[eSpellDimensionWalk].m_mastery_bonus[i]==distances[i],
              "A previous computer turn cannot leak a spell restriction into the next profile");
    const char* scripts="difficulty_ai 2101249\n"; // Easy, payday 2, rise 2.
    check(Era::beginScenario(false,scripts), "Open a map without hired computer heroes");
    Era::startMemory();
    gpGame->day=2;
    Era::store(Era::ChallengeChoice,3+5,2); // PaidDay for seat five in pre-module saves.
    runRivalTurn(5);
    check(gpGame->player[5].resources[GOLD]==50, "Honor the old seat's payment receipt");
    gpGame->day=3;
    runRivalTurn(5);
    runRivalTurn(5);
    check(gpGame->player[5].resources[GOLD]==3050,
          "The next day pays once even if the hero walk was empty");
    for (int humanFirst=0;humanFirst<=1;++humanFirst) {
        startingPlayers();
        firstDay();
        gpGame->day=2;
        gpGame->player[1].isHuman=gpGame->player[1].isLocal=true;
        gpGame->playerDead[1]=gpGame->playerDead[4]=false;
        check(Era::beginScenario(false,scripts), "Open the map before the first payment");
        Era::startMemory();
        hero* lead=transferHero(eHeroGem,1,7);
        hero* second=transferHero(eHeroRion,1,9);
        second->playerOwner=4;
        hero* person=transferHero(eHeroIvor,1,11);
        person->playerOwner=0;
        hero* all[]={lead,second,person};
        for (int i=0;i<3;++i) {
            all[i]->heroArmy.Add(eCreaturePikeman,12,0);
            all[i]->experience=0;
            all[i]->mana=5;
            all[i]->currMobility=1200;
        }
        playerData& p=gpGame->player[5];
        int messages=Headless::said.size();
        if (humanFirst)
            runRivalTurn(0);
        runRivalTurn(5);
        check(p.resources[GOLD]==3050 && p.resources[WOOD]==52 &&
              lead->experience==1000 && lead->mana==15 && lead->heroArmy.numTroops[0]==15 &&
              lead->currMobility==1500 && second->currMobility==1200 && person->currMobility==1200,
              "Day two uses Normal before income in either order and moves only the active computer");
        check(Headless::said.size()==messages+humanFirst,
              "Only a human sees the new level notification");
        {
            TGzFile save("rival-payday.gz","wb6");
            check(Era::saveState(&save), "Save partway through payday");
        }
        {
            TGzFile save("rival-payday.gz","rb");
            check(Era::beginScenario(true,scripts) && Era::loadState(&save), "Resume partway through payday");
        }
        Era::loadOptions();
        messages=Headless::said.size();
        runRivalTurn(5);
        runRivalTurn(0);
        runRivalTurn(1);
        check(Headless::said.size()==messages+1-humanFirst,
              "The first local human receives the notice once across a save and hot seat turns");
        second->currMobility=1800; // NextPlayer's reset.
        runRivalTurn(4);
        runRivalTurn(4);
        check(p.resources[GOLD]==3050 && lead->currMobility==1500 &&
              gpGame->player[4].resources[GOLD]==3050 && second->currMobility==2100 &&
              second->experience==1000 && second->heroArmy.numTroops[0]==15 &&
              person->experience==0 && person->heroArmy.numTroops[0]==12,
              "After reset and load each computer receives movement, income and troops once");
    }
}

class DifficultyShooter : public type_AI_combat_data {
public:
    explicit DifficultyShooter(hero* h)
        : type_AI_combat_data(h,&h->heroArmy,1.0,NULL,NULL,NULL) {}
    int percent() const
    {
        return creatures.size()==1 ? int(creatures[0].ranged_modifier*100+0.5) : -1;
    }
};

static void checkQuickBattleRules()
{
    startingPlayers();
    firstDay();
    hero* lead=transferHero(eHeroRion,1,4);
    lead->SetSS(eSecSkillArchery,eMasteryNone);
    lead->heroArmy.Add(eCreatureLightCrossbowman,1,0);
    check(DifficultyShooter(lead).percent()==20,
          "An untrained archer still shoots at one fifth strength in quick combat");
    lead->SetSS(eSecSkillArchery,eMasteryExpert);
    check(DifficultyShooter(lead).percent()==30,
          "Expert Archery adds half the base shot");
    lead->heroArmy.armies[0]=eCreatureHeavyCrossbowman;
    check(DifficultyShooter(lead).percent()==60,
          "A marksman doubles the shot including Archery");

    // Seeds 151 and 199 open with the endpoints 0 and 100 respectively.
    for (int i=0;i<4;++i) {
        hero* winner=transferHero(i==1 ? eHeroGem : eHeroRion,1,4);
        hero* loser=transferHero(i==1 ? eHeroRion : eHeroGem,1,6);
        winner->experience=loser->experience=0;
        loser->playerOwner=4;
        gpGame->playerDead[4]=false;
        winner->heroArmy.Add(eCreaturePikeman,3,0);
        loser->heroArmy.Add(eCreaturePikeman,1,0);
        check(winner->add_to_backpack(eArtifactCentaursAxe) &&
              loser->equip_artifact(eArtifactSwordOfHellfire,eArtifactSlotRightHand) &&
              loser->add_to_backpack(eArtifactHolyGrail),
              "Equip the two sides of the simulated battle");
        hero* a=i==2 ? NULL : winner;
        hero* b=i==3 ? NULL : loser;
        type_AI_combat_data won(a,&winner->heroArmy,1.0,b,NULL,NULL);
        type_AI_combat_data lost(b,&loser->heroArmy,1.0,a,NULL,NULL);
        SRand(i==1 ? 199 : 151);
        won.do_aftermath(lost,NULL,0);
        const bool duel=a && b;
        check(Random(0,100)==(i==0 ? 9 : i==1 ? 7 : 0),
              "Quick combat draws once for retreat only when both sides have a hero");
        check(Era::artifactCopies(winner,eArtifactCentaursAxe,false)==1 &&
              Era::artifactCopies(winner,eArtifactSwordOfHellfire,false)==(duel ? 1 : 0) &&
              Era::artifactCopies(loser,eArtifactSwordOfHellfire,false)==(duel ? 0 : 1) &&
              Era::artifactCopies(winner,eArtifactHolyGrail,false)==0 &&
              Era::artifactCopies(loser,eArtifactHolyGrail,false)==(duel ? 0 : 1),
              "Even at zero the loser cannot flee with the sword and the Grail never transfers");
    }
}

static void checkDifficultyMenu()
{
    const int player=giCurPlayer;
    playerData* current=gpCurPlayer;
    startingPlayers();
    firstDay();
    giCurPlayer=0;
    gpCurPlayer=&gpGame->player[0];
    const int days[]={1,2,2,3};
    const int used[]={0,0,2,2};
    for (int i=0;i<4;++i) {
        gpGame->day=days[i];
        Era::store(Era::ChallengeChoice,2,used[i]);
        {
            TGzFile save("difficulty-menu.gz","wb6");
            check(Era::saveState(&save),"Save the last day the player accepted a difficulty edit");
        }
        {
            TGzFile save("difficulty-menu.gz","rb");
            check(Era::beginScenario(true,"difficulty_ai 0\n") && Era::loadState(&save),
                  "Load the difficulty choice before the first right click");
        }
        Era::loadOptions();
        Headless::silence();
        Headless::answers.push_back(DIALOG_RETURN_DECLINE);
        check(Era::difficultyMenu() && Headless::said.size()==1 &&
              Headless::answers.size()==(i==0 || i==2 ? 1 : 0) &&
              Era::read(Era::ChallengeChoice,2)==used[i],
              "Right click after loading asks except on day one or a spent day, declining costs nothing");
    }
    Headless::silence();
    gpGame->player[0].isLocal=false;
    check(!Era::difficultyMenu() && Headless::said.empty(),
          "The difficulty menu stays closed for a remote player");
    gpGame->player[0].isLocal=true;
    giCurPlayer=player;
    gpCurPlayer=current;
}
