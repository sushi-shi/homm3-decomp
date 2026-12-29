namespace FixNight {

static bool acceptWindow(int kind, Era::WindowState&, Era::WindowDriver* driver)
{
    if (!driver)
        return false;
    Era::Window click = {0};
    static Era::WindowResult reply;
    memset(&reply,0,sizeof(reply));
    click.window = kind;
    click.action = Era::WindowActionRelease;
    click.item = 1;
    driver->answer(click,reply);
    return reply.close == Era::WindowCloseAccept;
}

static hero* visitor(type_point place)
{
    hero* who = gpGame->GetHero(eHeroGem);
    who->initialize(eHeroGem);
    who->playerOwner = 0;
    who->mapX = place.x;
    who->mapY = place.y;
    who->mapZ = place.z;
    giCurPlayer = giThisGamePos = 0;
    gpCurPlayer = &gpGame->player[0];
    gbGoSolo = false;
    NewmapCell* cell = gpGame->get_cell(place);
    cell->GroundSet = eTerrainGrass;
    cell->Passable = true;
    cell->IsBlocked = cell->is_trigger = false;
    cell->type = NOTHING;
    return who;
}

enum RescueCase { Wounded, Alive, Recruit, Lost, Nobody, Again, Replaced, Reassigned };
static RescueCase rescue;
static int receipt, offers;

static int reward(const char*, const std::vector<type_dialog_resource>& pictures, int type,
                  const char (*)[24], Era::PictureLayout)
{
    ++offers;
    check(!pictures.empty() && pictures.back().resource == GOLD,
          "the rescue receipt displays gold for the survivors");
    if (!pictures.empty())
        receipt = pictures.back().qualifier;
    if (rescue == Reassigned)
        gpGame->GetHero(eHeroGem)->playerOwner = 5;
    if (type == NORMAL_DIALOG_CHOOSE)
        return rescue == Recruit ? DIALOG_RETURN_CHOICE_1 : DIALOG_RETURN_CHOICE_2;
    return DIALOG_RETURN_OK;
}

static int ransom(const char*, const std::vector<type_dialog_resource>& pictures, int type,
                  const char (*labels)[24], Era::PictureLayout)
{
    check(type==NORMAL_DIALOG_CHOOSE && pictures.size()==2 && labels &&
          pictures[0].resource==GOLD && pictures[0].qualifier==275-offers &&
          atoi(labels[0])==pictures[0].qualifier,
          "the ransom price and caption both fit the treasury");
    ++offers;
    if (offers==1)
        ++gpCurPlayer->resources[GOLD];
    return DIALOG_RETURN_CHOICE_1;
}

struct RescueFight {
    static void deploy(hero* who, bool first)
    {
        TestBattle active;
        combatManager& battle = *active.battle;
        battle.Heroes[0] = who;
        battle.Armies[0][0].Init(eCreatureLightCrossbowman,8,who,COMBAT_ATTACKER,0,87,0);
        Era::joinBattle(battle);
        army& friends = battle.Armies[0][1];
        check(friends.armyType == eCreaturePikeman && friends.numTroops == 7 && friends.gridIndex == 94,
              "seven Pikemen deploy in the center of the rescue");
        if (first) {
            friends.numTroops = 0;
            return;
        }
        if (rescue == Wounded || rescue == Again) {
            friends.numTroops = 4;
            friends.numTroopsBattleResurrected = 1;
        } else if (rescue == Nobody)
            friends.numTroops = 0;
        else if (rescue == Replaced)
            friends.Init(eCreaturePikeman, 7, who, COMBAT_ATTACKER, 1, 94, 1);
        Era::finishRescue();
    }

    int battle(hero* who, TCreatureType kind, int* count, NewmapCell*, type_point,
               TCreatureType, int, int, TCreatureType, int, int, Era::MonsterEncounter*)
    {
        check(Era::openField() && kind == eCreaturePikeman && *count == 1 &&
              !(who->formation & hero::PlacementFormation),
              "the rescue opens an unoccupied battlefield with an ordinary formation");
        Era::BattlePreparation attempt(NULL, NO_PLAYER);
        {
            Era::BattlePreparation ordinary(NULL, NO_PLAYER);
            check(!Era::openField(), "an unrelated nested battle inherits no rescue");
        }
        check(Era::openField(), "the original rescue is still pending");
        armyGroup enemies;
        enemies.Initialize();
        enemies.Add(eCreaturePikeman, 1, 6);
        Era::joinConflict(enemies);
        check(!enemies.get_creature_total(eCreaturePikeman),
              "the rescue replaces the whole placeholder army");
        check(enemies.get_creature_total(eCreatureHalberdier)>0,"the rescue deploys its actual enemies");
        if (rescue == Again) {
            deploy(who,true);
            attempt.retry();
        }
        deploy(who,false);
        return rescue == Lost ? COMBAT_WINNER_RIGHT : COMBAT_WINNER_LEFT;
    }
};

} // namespace FixNight

static void checkFixRescue()
{
    using namespace FixNight;
    TestBattle context;
    gpGame->day = 2;
    const type_point place(15,15,0);
    hero* who = visitor(place);
    who->heroArmy.Initialize();
    who->heroArmy.Add(eCreatureLightCrossbowman,8,0);
    who->formation = hero::PlacementFormation;
    bool (*show)(int,Era::WindowState&,Era::WindowDriver*) = Era::showWindow;
    Headless::replace(show,acceptWindow);
    Headless::replace(Era::askPictures,reward);
    replaceMember(&advManager::CombatMonsterEvent,&RescueFight::battle);
    Era::NightSite conflict = {7,0,3,eCreaturePikeman,eCreatureHalberdier};
    const int unit = akCreatureTypeTraits[eCreaturePikeman].cost[GOLD]/2;
    const int remaining[] = {3,7,7,0,0,3,0,7};
    for (int i=Wounded; i<=Reassigned; ++i) {
        rescue = RescueCase(i);
        receipt = offers = 0;
        int before = who->heroArmy.get_creature_total(eCreaturePikeman);
        gpCurPlayer->resources[GOLD] = 100;
        check(Era::plantNight(place,conflict) && patrolNight(who,true) && !Era::openField() &&
              (who->formation & hero::PlacementFormation) && !patrolNight(who,true),
              "rescue returns the formation and consumes the encounter once");
        int value = remaining[i]*unit;
        int credited = rescue==Recruit || rescue==Reassigned ? 0 : value;
        check(offers==(value>0) && receipt==value && gpCurPlayer->resources[GOLD]==100+credited,
              "rescue pays the displayed gold per permanent survivor of the final battle");
        check(who->heroArmy.get_creature_total(eCreaturePikeman)==before+(rescue==Recruit ? 7 : 0),
              "only a complete rescue can recruit all seven instead of taking their gold");
        who->playerOwner = 0;
    }
    Headless::replace(Era::askPictures,ransom);
    hero* zero=gpGame->GetHero(THeroID(0));
    zero->playerOwner=-1;
    Era::store(Era::AssassinsHired,zero->id,3);
    gpCurPlayer->resources[GOLD]=INT_MAX-275;
    offers=0;
    Era::BattleRewards(who,zero,NULL).complete(0,false,true,false,false,NULL);
    check(offers==1 && gpCurPlayer->resources[GOLD]==INT_MAX-274 &&
          Era::read(Era::AssassinsHired,zero->id)==3,
          "a changed balance voids the old ransom without consuming the captives");
    Era::BattleRewards(who,zero,NULL).complete(0,false,true,false,false,NULL);
    Era::BattleRewards(who,zero,NULL).complete(0,false,true,false,false,NULL);
    check(offers==2 && gpCurPlayer->resources[GOLD]==INT_MAX &&
          !Era::read(Era::AssassinsHired,zero->id) && !Era::read(Era::AssassinsHired,who->id),
          "the revised ransom credits exactly the displayed amount once");
}

namespace FixNight {
// Day-one dimensions are inclusive in the random API. Visit the origin and
// the opposite corner and verify no extra coordinate can reach the script.
static int axes;
static bool outside;
static int draw(int low, int high)
{
    if (!low && high>=MAP_WIDTH-1) {
        ++axes;
        if (high>=MAP_WIDTH)
            outside = true;
        return axes<=2 ? 0 : high;
    }
    if (low==1 && high==3)
        return 3;
    return low;
}
}

static void checkFixNightSquares()
{
    using namespace FixNight;
    const type_point first(0,0,0), last(MAP_WIDTH-1,MAP_HEIGHT-1,0);
    hero* who=visitor(first);
    NewmapCell* corner=gpGame->get_cell(last);
    corner->GroundSet=eTerrainGrass;
    corner->Passable=true;
    corner->IsBlocked=corner->is_trigger=false;
    corner->type=NOTHING;
    int (*gameRoll)(int,int)=Random;
    Headless::replace(gameRoll,draw);
    gpGame->day=gpGame->week=gpGame->month=1;
    axes=0;
    outside=false;
    Era::SiteScan(Era::SiteStageScatter).scatter();
    check(axes==2*(MAP_WIDTH*MAP_HEIGHT/36) && !outside && Era::read(Era::NightEvents,8*Era::tile(first))==1 &&
          Era::read(Era::NightEvents,8*Era::tile(last))==1,
          "day one samples both corners without a coordinate past the last square");
    who->playerOwner=5;
    playerData& p=gpGame->player[5];
    p.resources[WOOD]=0;
    check(patrolNight(who,false) && p.resources[WOOD]==10,"the origin holds a searchable stash");
    who->mapX=last.x;
    who->mapY=last.y;
    check(patrolNight(who,false) && p.resources[WOOD]==20,"the far corner holds a searchable stash");
    corner->IsBlocked=true;
    Era::SiteScan(Era::SiteStageScatter).scatter();
    check(!patrolNight(who,false),"a blocked edge still rejects an encounter");

    // A real roster walk. A blocked roll still commissions the patrol.
    giCurPlayer=5;
    gpCurPlayer=&p;
    gpGame->playerDead[5]=false;
    p.isHuman=false;
    p.numHeroes=1;
    p.heroes[0]=who->id;
    const type_point nearby(last.x-1,last.y,0);
    NewmapCell* patch=gpGame->get_cell(nearby);
    patch->GroundSet=eTerrainGrass;
    patch->IsBlocked=patch->is_trigger=false;
    patch->type=NOTHING;
    Era::NightSite stash={0,WOOD,7,eCreaturePikeman,-1,18};
    int before=axes;
    check(Era::plantNight(nearby,stash) && Era::TurnOrder(Era::TurnPhaseReady,5,false).finish() &&
          axes==before && p.resources[WOOD]==20,"day one has no additional placement or patrol");
    gpGame->day=2;
    check(Era::TurnOrder(Era::TurnPhaseReady,5,false).finish() && axes==before+2 && p.resources[WOOD]==27 &&
          !Era::read(Era::NightEvents,8*Era::tile(nearby)),"a blocked daily placement still searches the owner's roster");
    corner->IsBlocked=false;
    check(Era::TurnOrder(Era::TurnPhaseReady,5,false).finish() && axes==before+4 && p.resources[WOOD]==37 &&
          !Era::read(Era::NightEvents,8*Era::tile(last)),"a day-two placement precedes that seat's patrol");
    giCurPlayer=0;
    gpCurPlayer=&gpGame->player[0];
    p.numHeroes=0;

    // Computer spending limit for events with a price of forty mana.
    Era::NightSite ghost = {4,0,2,-1,-1};
    for (int mana=79; mana<=81; ++mana) {
        who->mana=mana;
        p.resources[ORE]=0;
        check(Era::plantNight(last,ghost) && patrolNight(who,false) &&
              who->mana==(mana<80 ? mana : mana-40) && p.resources[ORE]==(mana<80 ? 0 : 3),
              "the computer pays forty mana only when it can keep at least half");
    }
    who->playerOwner=0;
    who->mana=40;
    gpCurPlayer->resources[ORE]=0;
    bool (*show)(int,Era::WindowState&,Era::WindowDriver*)=Era::showWindow;
    Headless::replace(show,declineNightWindow);
    check(Era::plantNight(last,ghost) && patrolNight(who,true) && who->mana==40 &&
          !gpCurPlayer->resources[ORE],"declining the ghost preserves mana and awards no ore");
    Headless::replace(show,acceptWindow);
    check(Era::plantNight(last,ghost) && patrolNight(who,true) && !who->mana &&
          gpCurPlayer->resources[ORE]==3,"the human pays the quoted mana and keeps all three rolled ore");
}

namespace FixNight {
// Same portrait gestures as oracle/pictures/night-orders.txt. Card 14
// describes the stack, label 15 its size, and 21 the price or new count.
enum Edit { Decline, Swap, Split, Dismiss, LateSwap, FreshSlot, MovedSeat, ChangeOwner, SpendGold, Convert, Vacate };
static Edit portraitEdit;
static int visits;

static void swapSlots(armyGroup& a, int from, int to)
{
    Era::swapRanks(a,from,a,to);
    TCreatureType type=a.armies[from];
    int count=a.numTroops[from];
    a.armies[from]=a.armies[to];
    a.numTroops[from]=a.numTroops[to];
    a.armies[to]=type;
    a.numTroops[to]=count;
}

static int editArmy(THeroID id, int noDismiss, int, bool)
{
    check(id==eHeroGem && noDismiss,"the portrait opens the hero who received this offer");
    ++visits;
    armyGroup& a=gpGame->GetHero(id)->heroArmy;
    switch (portraitEdit) {
    case Decline: case Swap: case Convert:
        swapSlots(a,1,2);
        break;
    case Split:
        a.numTroops[1]=3;
        a.armies[3]=eCreatureLightCrossbowman;
        a.numTroops[3]=3;
        Era::syncRanks(a);
        break;
    case Dismiss:
        Era::removeStack(a,1);
        break;
    case Vacate:
        swapSlots(a,2,3);
        break;
    default:
        break;
    }
    return 0;
}

static void inspectOffer(const Era::WindowResult& r,bool revised)
{
    bool convert = portraitEdit==Convert || portraitEdit==Vacate;
    bool split = revised && portraitEdit==Split;
    bool asked=false, portrait=false, count=false, value=false;
    for (int i=0; i<r.count; ++i) {
        const Era::WindowChange& one=r.changes[i];
        if (one.item==14 && one.op==Era::WindowChangeFrame)
            portrait = one.value==(convert ? eCreatureGriffin : eCreatureLightCrossbowman)+2;
        if (one.op!=Era::WindowChangeText)
            continue;
        if (one.item==8)
            asked = one.text[0]!=0;
        if (one.item==15)
            count = !strcmp(one.text,convert ? "- 2" : split ? "3" : "6");
        if (one.item==21)
            value = !strcmp(one.text,convert ? "+ 1" : split ? "- 100" : "- 138");
    }
    check(asked && portrait && count && value,revised ?
          "returning from the portrait redraws the current stack, size and full price" :
          "the opening cards identify the original stack and offer");
}

static bool portraitWindow(int kind, Era::WindowState&, Era::WindowDriver* driver)
{
    if (!driver)
        return false;
    Era::Window e={0};
    static Era::WindowResult r;
    memset(&r,0,sizeof(r));
    e.window=kind;
    e.action=Era::WindowActionOpen;
    driver->answer(e,r);
    inspectOffer(r,false);
    memset(&r,0,sizeof(r));
    e.action=Era::WindowActionRelease;
    e.item=9;
    driver->answer(e,r);
    if (portraitEdit==Dismiss) {
        check(r.close==Era::WindowCloseCancel,"dismissing the only shooter closes the obsolete offer");
        return false;
    }
    inspectOffer(r,true);
    memset(&r,0,sizeof(r));
    e.item=portraitEdit==Decline ? 2 : 1;
    driver->answer(e,r);
    hero* who=gpGame->GetHero(eHeroGem);
    if (portraitEdit==LateSwap)
        swapSlots(who->heroArmy,1,2);
    else if (portraitEdit==FreshSlot) {
        // A new stack can have exactly the quoted unit, size and XP.
        Era::removeStack(who->heroArmy,1);
        who->heroArmy.armies[1]=eCreatureLightCrossbowman;
        who->heroArmy.numTroops[1]=6;
        Era::syncRanks(who->heroArmy);
    } else if (portraitEdit==MovedSeat)
        giCurPlayer=5;
    else if (portraitEdit==ChangeOwner)
        who->playerOwner=5;
    else if (portraitEdit==SpendGold)
        gpCurPlayer->resources[GOLD]=20;
    return r.close==Era::WindowCloseAccept;
}

struct FailedGift {
    bool decline(const type_artifact& gift,bool,bool)
    {
        check(gift.type==eArtifactCentaursAxe && gpCurPlayer->resources[GOLD]==9000,
              "delivery sees the reservation before assembly and victory callbacks");
        ++visits;
        return false;
    }
};
}

static void checkFixNightOrders()
{
    using namespace FixNight;
    const type_point p(15,15,0);
    gpGame->day=2;
    hero* who=visitor(p);
    bool (*show)(int,Era::WindowState&,Era::WindowDriver*)=Era::showWindow;
    Headless::replace(show,portraitWindow);
    Headless::replace(HeroView,editArmy);
    Era::NightSite instructor = {2,GOLD,0,-1,-1,2,0};
    Era::NightSite necromancer = {5,0,3,-1,-1,2,2};
    const int key=8*Era::tile(p);
    i32& gold=gpCurPlayer->resources[GOLD];
    armyGroup& a=who->heroArmy;
    for (int i=Decline; i<=Vacate; ++i) {
        portraitEdit=Edit(i);
        visits=0;
        bool convert=portraitEdit==Convert || portraitEdit==Vacate;
        gold=10000;
        who->playerOwner=0;
        who->currMobility=1560;
        for (int j=0; j<7; ++j)
            Era::clearRank(a,j);
        a.Initialize();
        a.armies[1]=eCreatureLightCrossbowman;
        a.numTroops[1]=convert ? 8 : 6;
        a.armies[2]=eCreatureGriffin;
        a.numTroops[2]=2;
        Era::syncRanks(a);
        check(Era::plantNight(p,convert ? necromancer : instructor) && patrolNight(who,true) &&
              visits==1,"one portrait edit occurs before the final choice");
        giCurPlayer=0;
        bool paid = portraitEdit==Swap || portraitEdit==Split;
        int cost = portraitEdit==Swap ? 138 : portraitEdit==Split ? 100 : 0;
        check(gold==(portraitEdit==SpendGold ? 20 : 10000-cost) && who->currMobility==(paid ? 0 : 1560),
              "only the accepted live lesson costs gold and movement");
        if (convert) {
            int target=portraitEdit==Convert ? 1 : 3;
            check(a.armies[target]==172 && a.numTroops[target]==1 &&
                  a.get_creature_total(eCreatureLightCrossbowman)==8 && !a.get_creature_total(eCreatureGriffin) &&
                  (portraitEdit==Convert || a.armies[2]==eCreatureNone) && !Era::read(Era::NightEvents,key),
                  "the conversion follows the moved Griffins without deleting Archers or filling the vacated slot");
        } else if (portraitEdit==Split) {
            check(a.numTroops[1]==3 && a.numTroops[3]==3 && Era::veteran(a,1,0,false)==35000 &&
                  !Era::veteran(a,3,0,false),"the repriced lesson trains only the three selected Archers");
        } else if (portraitEdit==Decline || portraitEdit==Swap) {
            check(a.armies[1]==eCreatureGriffin && !Era::veteran(a,1,0,false) &&
                  a.armies[2]==eCreatureLightCrossbowman && Era::veteran(a,2,0,false)==(paid ? 35000 : 0) &&
                  !Era::read(Era::NightEvents,key),
                  "the instructor follows the moved Archers and honors decline without undoing the swap");
        } else {
            check(!Era::veteran(a,1,0,false) && !Era::veteran(a,2,0,false) &&
                  Era::read(Era::NightEvents,key)==3,
                  "missing troops, new owners, a changed stack or insufficient gold leave the lesson available");
        }
    }

    Headless::replace(show,acceptWindow);
    Era::NightSite merchant={1,GOLD,1000,-1,-1,eArtifactCentaursAxe};
    who->setPlace(eArtifactSlotRightHand,eArtifactSwordOfHellfire);
    for (int slot=0; slot<HERO_BACKPACK_CAPACITY; ++slot)
        who->add_to_backpack(eArtifactSwordOfHellfire,-1);
    check(Era::plantNight(p,merchant) && patrolNight(who,true) && gold==10000 &&
          Era::read(Era::NightEvents,key)==2 && who->get_number_in_backpack(true)==HERO_BACKPACK_CAPACITY,
          "a full backpack and occupied hand leave the artifact with the merchant and the gold with the hero");
    who->clearBackpackSlot(0);
    check(patrolNight(who,true) && gold==9000 && who->get_backpack(0).type==eArtifactCentaursAxe &&
          !patrolNight(who,true),"a free slot lets the same merchant deliver once at the original price");
    who->clearBackpackSlot(0);
    gold=10000;
    visits=0;
    replaceMember(&hero::GiveArtifact,&FailedGift::decline);
    check(Era::plantNight(p,merchant) && patrolNight(who,true) && visits==1 &&
          gold==10000 && Era::read(Era::NightEvents,key)==2,
          "a failed grant after preflight restores the payment and the offer");
}
