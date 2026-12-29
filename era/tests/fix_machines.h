#include "textwdgt.h"
#include "era_stock.h"
#include "savegame.h"

// Checked in isolation for each group of related options.
namespace FixMachines {

static void reloadMachineSave()
{
    {
        TGzFile save("machines.gz","wb6");
        check(Era::saveState(&save),"write the machine history");
    }
    TGzFile saved("machines.gz","rb");
    check(Era::loadState(&saved),"reload the machine history");
}

static void history()
{
    hero* lead = gpGame->GetHero(eHeroGem);
    lead->initialize(eHeroGem);
    lead->playerOwner = 0;
    lead->Level = 12;
    const int key = 3*lead->id;
    int i;
    for (i=0; i<3; ++i) {
        check(lead->equip_artifact(TArtifact(eArtifactBallista+i),TArtifactSlot(eArtifactSlotWarMachine1+i)),
              "equip three different machines for an old save");
        Era::store(Era::MachineLevel,key+i,1<<i);
    }
    // Reference 54+73 wrote 1, 2 and 4 for two Ballistas, three Carts
    // and five Tents. It displayed levels 3, 6 and 4 respectively.
    Era::store(Era::MachineStockpile,3*kNumHeroes,0);
    for (i=0; i<2; ++i) {
        reloadMachineSave();
        check(Era::machineAmount(lead,0)==2 && Era::machineAmount(lead,1)==3 &&
              Era::machineAmount(lead,2)==5 && Era::read(Era::MachineLevel,key)==2 &&
              Era::read(Era::MachineLevel,key+1)==5 && Era::read(Era::MachineLevel,key+2)==3,
              "an old combined profile keeps its counts and all three previous levels on both loads");
    }
    Era::store(Era::MachineDisabled,key+1,1);
    {
        TestBattle match;
        combatManager& b = *match.battle;
        b.Heroes[0] = lead;
        b.EventCell = NULL;
        b.numArmies[0] = 0;
        Era::machineStart(b);
        check(!Era::deployMachine(b.Armies[0][0],lead,eCreatureAmmoCart,1,0,0,68),
              "an absent Cart is not deployed");
        Era::collectMachines(b,1);
        check(Era::machineAmount(lead,1)==3,"all three Carts left at home survive a loss");

        Era::store(Era::MachineDisabled,key+1,0);
        lead->mana = 20;
        lead->SetPrimarySkill(ePriSkillKnowledge,1);
        lead->SSLevel[eSecSkillIntelligence] = eMasteryNone;
        Era::machineStart(b);
        army& cart = b.Armies[0][0];
        b.numArmies[0] = Era::deployMachine(cart,lead,eCreatureAmmoCart,1,0,0,68);
        Era::settleMachines(b,false);
        check(b.numArmies[0]==1 && cart.numTroops==3,"three active Carts share the same starting mana");
        lead->mana = 27;
        b.turn_number = 1;
        Era::countRound(b);
        Era::machineRound(b);
        check(lead->mana==27,"Carts do not drain mana gained from Magic Channel");
        lead->mana = 18;
        b.turn_number = 2;
        Era::countRound(b);
        Era::machineRound(b);
        check(lead->mana==20,"three Carts recover only the two points missing from the initial amount");
        cart.sMonInfo.attributes |= creatureDead;
        lead->mana = 5;
        b.turn_number = 3;
        Era::countRound(b);
        Era::machineRound(b);
        check(lead->mana==5,"neither option restores mana from a dead stack with stale troop count");
        cart.sMonInfo.attributes &= ~creatureDead;
        Era::collectMachines(b,0);
        b.Heroes[0] = NULL;
    }
    check(Era::collectExtraMachine(lead,eArtifactAmmoCart) && Era::machineAmount(lead,1)==4 &&
          Era::read(Era::MachineLevel,key+1)==5 && Era::read(Era::MachineLevel,key+2)==3,
          "picking up another Cart changes neither Cart nor Tent upgrades");

    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.id = 0;
    city.occupyingHero = lead->id;
    city.garrisonHero = eHeroNone;
    city.townType = eTownCastle;
    city.playerOwner = 0;
    city.set_mask(bitNumber[HALL_VILLAGE_ID] | bitNumber[BLACKSMITH_ID]);
    gNeutralBuildingNames[BLACKSMITH_ID] = "Blacksmith";
    lead->playerOwner = city.playerOwner = 5;
    const i32 gold = gpGame->player[5].resources[GOLD];
    Era::machineVisit(lead,&city);
    check(Era::read(Era::MachineLevel,key)==5 && Era::machineAmount(lead,0)==2 &&
          gpGame->player[5].resources[GOLD]==gold,
          "three free upgrades do not grant the AI extra Ballistas");
    lead->playerOwner = 0;
    Era::carryHero(*lead);
    const hero old = *lead;
    Era::resetMachineHistory(lead->id);
    Era::transferHero(old,*lead,lead->playerOwner);
    hero detached = *lead;
    Era::transferMachines(old,detached,7);
    Era::transferMachines(*gpGame->GetHero(eHeroRion),*lead,7);
    check(!Era::read(Era::MachineLevel,key) && Era::machineAmount(lead,0)==1,
          "a stale recipient and a different returning hero cannot assign equipment");
    Era::transferMachines(old,*lead,5);
    check(Era::machineAmount(lead,0)==2 && Era::machineAmount(lead,1)==1 &&
          Era::machineAmount(lead,2)==5 && Era::read(Era::MachineLevel,key+1)==5,
          "a map retaining Ballistas and Tents only cannot add copies to a new Cart");
    Era::dropMachine(lead,2);
    check(!Era::machineAmount(lead,2) && Era::read(Era::MachineLevel,key+2)==3 &&
          lead->equip_artifact(eArtifactFirstAidTent,eArtifactSlotWarMachine3) && Era::machineAmount(lead,2)==1,
          "a replacement Tent starts with one copy and keeps its hero's upgrades");

    // A previous campaign save has no layout marker. It uses the same
    // mixed record as the old single-map save at the start of this check.
    Era::store(Era::CarriedMachine,6*kNumHeroes+lead->id,0);
    for (i=0; i<3; ++i)
        Era::store(Era::CarriedMachine,key+i,1<<i);
    lead->remove_artifact(eArtifactSlotWarMachine3);
    Era::transferMachines(old,*lead,5);
    check(Era::machineAmount(lead,0)==2 && Era::machineAmount(lead,1)==1 &&
          !Era::read(Era::MachineStockpile,key+2) && Era::read(Era::MachineLevel,key+1)==5,
          "an old campaign save imports upgrades and ignores excluded or missing equipment");
}

static void artifactLock()
{
    hero* lead = gpGame->GetHero(eHeroCragHack);
    lead->initialize(eHeroCragHack);
    lead->playerOwner = 0;
    gpGame->day = gpGame->week = gpGame->month = 1;
    const TArtifact helm = eArtifactHelmOfHeavenlyEnlightenment;
    int base[kNumPrimarySkills], worn[kNumPrimarySkills], i;
    for (i = 0; i < kNumPrimarySkills; ++i)
        base[i] = lead->GetPrimarySkill(i);
    check(lead->equip_artifact(helm, eArtifactSlotHead), "equip a helmet that affects every primary skill");
    for (i = 0; i < kNumPrimarySkills; ++i) {
        worn[i] = lead->GetPrimarySkill(i);
        check(worn[i] > base[i], "helmet grants a real bonus before the seal");
    }
    Era::setFate(lead, Era::LockedPlace, 0, 0);
    Era::addFate(lead, Era::LockedPlace, -1, 1);
    reloadMachineSave();
    reloadMachineSave();
    gpGame->day = 2;
    Era::fatesMorning(0);
    check(Era::reservedSlots(lead, 1) == 1 && !lead->HasArtifact(helm) &&
          !lead->equip_artifact(eArtifactHelmOfTheAlabasterUnicorn, eArtifactSlotHead),
          "two seals and two loads leave one unavailable helmet slot on the extended final day");
    for (i = 0; i < kNumPrimarySkills; ++i)
        check(lead->GetPrimarySkill(i) == base[i], "an invisible helmet grants no primary bonuses");
    gpGame->day = 3;
    Era::fatesMorning(0);
    check(!Era::reservedSlots(lead, 1) && lead->get_artifact(eArtifactSlotHead).type == helm,
          "the extended seal returns the original helmet once");
    for (i = 0; i < kNumPrimarySkills; ++i)
        check(lead->GetPrimarySkill(i) == worn[i], "the returned helmet restores the full bonus once");

    // Reconstruct a save in which the first entry hid the helmet but
    // left its bonuses on the hero. A second Sphinx subtracted one.
    lead->setPlace(eArtifactSlotHead, type_artifact());
    lead->m_lockedSlotCounts[1] = 1;
    Era::store(Era::Fates, 0, Era::LockedPlace);
    Era::store(Era::Fates, 1, lead->id);
    Era::store(Era::Fates, 2, gpGame->get_current_turn());
    Era::store(Era::Fates, 4, (helm + 1) * 32 - 1);
    reloadMachineSave();
    reloadMachineSave();
    check(lead->GetPrimarySkill(0) == base[0], "the old packed seal loses its invisible bonus once");
    Era::liftFates(lead);
    check(lead->get_artifact(eArtifactSlotHead).type == helm && lead->GetPrimarySkill(0) == worn[0],
          "recover a packed helmet whose item number borrowed from the previous class");
    lead->remove_artifact(eArtifactSlotHead);
    for (i = 0; i < kNumPrimarySkills; ++i)
        check(lead->GetPrimarySkill(i) == base[i], "normal removal leaves no hidden bonus");

    check(lead->equip_artifact(eArtifactRingOfLife, eArtifactSlotRightRing), "equip one ring");
    Era::setFate(lead, Era::LockedPlace, 6, 2);
    check(lead->IsWieldingArtifact(eArtifactRingOfLife) &&
          !lead->equip_artifact(eArtifactRingOfVitality, eArtifactSlotLeftRing),
          "a seal takes the free ring slot before displacing an item");
    Era::liftFates(lead);
    check(lead->equip_artifact(eArtifactRingOfVitality, eArtifactSlotLeftRing), "fill both ring slots");
    Era::setFate(lead, Era::LockedPlace, 6, 2);
    Era::setFate(lead, Era::LockedPlace, -1, 3);
    check(!lead->IsWieldingArtifact(eArtifactRingOfLife) && lead->IsWieldingArtifact(eArtifactRingOfVitality),
          "a replacement duration leaves the second ring alone");
    lead->remove_artifact(eArtifactSlotLeftRing);
    check(lead->equip_artifact(eArtifactRingOfVitality, eArtifactSlotRightRing),
          "switch the other ring to the formerly occupied position");
    Era::liftFates(lead);
    check(lead->get_artifact(eArtifactSlotRightRing).type == eArtifactRingOfVitality &&
          lead->get_artifact(eArtifactSlotLeftRing).type == eArtifactRingOfLife,
          "a returning ring occupies the free slot without replacing the other one");

    gpGame->iGameType = GAME_TYPE_SOD;
    check(lead->equip_artifact(type_artifact(eSpellLightningBolt), eArtifactSlotMisc1) &&
          lead->SpellIsAvailable(eSpellLightningBolt), "a worn scroll grants its spell");
    for (i = 0; i < 4; ++i)
        check(lead->equip_artifact(type_artifact(eSpellMagicBolt), eArtifactSlotAny),
              "fill the remaining miscellaneous places");
    Era::setFate(lead, Era::LockedPlace, 8, 2);
    reloadMachineSave();
    check(!lead->SpellIsAvailable(eSpellLightningBolt) && lead->SpellIsAvailable(eSpellMagicBolt),
          "sealing a scroll suspends only that spell");
    Era::expireArtifactLocks();
    check(lead->get_artifact(eArtifactSlotMisc1).spell == eSpellLightningBolt &&
          lead->SpellIsAvailable(eSpellLightningBolt) && !Era::reservedSlots(lead, 9),
          "the campaign snapshot sees the original scroll and its spell");
    checkSavedValue(Era::CurseItem, 0, kNumArtifactSlots + 2, false, "reject a sealed item outside the doll");
    checkSavedValue(Era::CurseItem, 1, kNumArtifactTypes + 1, false, "reject an unknown sealed artifact");
    checkSavedValue(Era::CurseItem, 2, kNumSpells + 1, false, "reject an unknown sealed spell");
    checkSavedValue(Era::Fates, 1, kNumHeroes, false, "reject a curse owner outside the hero pool");
}

static void guardedPile()
{
    TestBattle context;
    giCurPlayer = 5;
    gpCurPlayer = &gpGame->player[5];
    gpCurPlayer->currHero = eHeroNone;
    gpAdvManager->bCurHeroMobile = true;
    gpGame->sSetup.difficulty = 0;
    // mapHero with experience runs the AI's eleven level-up decisions.
    // Keep Advanced Sorcery fixed independently of those skill rolls.
    hero* lead = mapHero(eHeroSorsha, 5, 1, eSecSkillSorcery, eMasteryAdvanced);
    lead->Level = 12;
    lead->experience = hero::GetExperience(12);
    lead->heroArmy.Initialize();
    lead->heroArmy.Add(eCreatureArchangel, 10, 0);
    const int key = lead->id * 16 + Era::Collector;
    Era::achieve(lead, Era::Collector, false, 20);
    const type_point place(2, 2, 0);
    NewmapCell* cell = gpGame->get_cell(place);
    cell->type = RESOURCE;
    cell->objectIndex = ORE;
    cell->extraInfo = 0;
    cell->custom_resource_info.custom = 1;
    cell->custom_resource_info.index = 0;
    cell->custom_resource_info.qty = 4;
    gpGame->worldMap.CustomTreasureList.resize(1);
    TreasureData& pile = gpGame->worldMap.CustomTreasureList[0];
    pile.HasCustomGuardians = true;
    pile.Guardians.Initialize();
    pile.Guardians.Add(eCreaturePikeman, 7, 0);
    const i32 ore = gpCurPlayer->resources[ORE];
    for (int visit = 0; visit < 5; ++visit) {
        Era::AdventureVisit refused(*lead, *cell, place, false);
        check(refused.enter() && !Era::plainPickup(*cell), "the pile requires a guard decision");
        refused.refuse();
        refused.finish();
    }
    reloadMachineSave();
    check(Era::pileSize(cell) == 4 && gpCurPlayer->resources[ORE] == ore &&
          Era::read(Era::Achievements, key) == 20 && pile.Guardians.HasCreatures(),
          "uncollected ore survives five visits and a reload without Sorcery or Collector bonuses");
    Era::AdventureVisit pickup(*lead, *cell, place, false);
    check(pickup.enter(), "approach the guarded pile");
    const int result = gpAdvManager->DoCombat(place, lead, &lead->heroArmy,
                                              -1, NULL, NULL, &pile.Guardians, 123, false, false);
    check(result == COMBAT_WINNER_LEFT && !pile.Guardians.HasCreatures(),
          "winning the fight clears the seven guards");
    if (result != COMBAT_WINNER_LEFT)
        return;
    check(lead->Level == 12 && lead->SSLevel[eSecSkillSorcery] == eMasteryAdvanced &&
          Era::read(Era::Achievements, key) == 20,
          "the guards leave level twelve, Advanced Sorcery and Collector rank four unchanged");
    check(pickup.resume(lead, cell) && pickup.preparePile(lead, cell) && !pickup.use() &&
          pickup.pickedUp() && pickup.amount() == 8,
          "four ore plus three for level twelve Advanced Sorcery and one for rank four Collector");
    check(!pickup.use() && Era::pileSize(cell) == 8, "one visit cannot collect the same pile twice");
    pickup.finish();
    pickup.finish();
    check(gpCurPlayer->resources[ORE] == ore + 8 && Era::read(Era::Achievements, key) == 21,
          "the successful pickup pays and advances Collector exactly once");
}

static void towns()
{
    gpGame->townPool.resize(2);
    town& yard = gpGame->townPool[0];
    town& smithy = gpGame->townPool[1];
    hero* first = gpGame->GetHero(eHeroThorgrim);
    hero* second = gpGame->GetHero(eHeroSorsha);
    first->Level = second->Level = 12;
    gpGame->playerDead[0] = gpGame->playerDead[5] = gpGame->playerDead[6] = false;
    gpGame->player[5].isHuman = gpGame->player[6].isHuman = false;
    first->playerOwner = yard.playerOwner = 5;
    second->playerOwner = smithy.playerOwner = 6;
    yard.id = 0;
    yard.townType = eTownStronghold;
    yard.garrisonHero = eHeroNone;
    yard.occupyingHero = first->id;
    smithy.id = 1;
    smithy.townType = eTownCastle;
    smithy.garrisonHero = second->id;
    smithy.occupyingHero = eHeroNone;
    yard.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[BLACKSMITH_ID]);
    smithy.set_mask(bitNumber[HALL_TOWN_ID] | bitNumber[BLACKSMITH_ID]);
    check(first->equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1) &&
          first->equip_artifact(eArtifactAmmoCart,eArtifactSlotWarMachine2) &&
          second->equip_artifact(eArtifactBallista,eArtifactSlotWarMachine1),
          "arm both computer heroes before a human player opens the day");
    {
        heroWindow meeting(0,0,100,100,0);
        textWidget labels[6];
        int i;
        for (i=0; i<6; ++i) {
            labels[i].id = 0x260 + i;
            meeting.AddWidget(&labels[i], APPEND_PRIORITY);
        }
        check(Era::collectExtraMachine(first,eArtifactBallista),"give only the first participant a second Ballista");
        Era::labelMachines(&meeting,0,first);
        Era::labelMachines(&meeting,1,second);
        check(labels[0].Text=="2" && labels[1].Text=="1" && labels[2].Text=="0" &&
              labels[3].Text=="1" && labels[4].Text=="0" && labels[5].Text=="0",
              "six machine labels show the two participants, independently of hero zero");
        Era::labelMachines(&meeting,0,second);
        Era::labelMachines(&meeting,1,first);
        check(labels[0].Text=="1" && labels[1].Text=="0" && labels[3].Text=="2" && labels[4].Text=="1",
              "a second meeting refreshes each side from its new participant");
        meeting.Close(false);
    }
    Era::machineDay(5);
    Era::machineDay(6);
    check(!Era::read(Era::MachineLevel,3*first->id) && Era::read(Era::MachineLevel,3*first->id+1)==3 &&
          Era::read(Era::MachineLevel,3*second->id)==3,
          "each owner gets its own smithy upgrades, without a free Ballista Yard");
    gpGame->day = 2;
    yard.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[EXTRA_1_ID]);
    Era::machineVisit(first,&yard);
    check(Era::read(Era::MachineLevel,3*first->id)==3 && Era::read(Era::MachineLevel,3*first->id+1)==3,
          "a built Yard works independently of the Stronghold smithy");
    gpGame->day = 3;
    yard.set_mask(bitNumber[HALL_CITY_ID] | bitNumber[BLACKSMITH_ID] | bitNumber[EXTRA_1_ID]);
    Era::machineDay(5);
    Era::machineVisit(first,&yard);
    check(Era::read(Era::MachineLevel,3*first->id)==6 && Era::read(Era::MachineLevel,3*first->id+1)==3,
          "both workshops share the same daily limit on a repeat visit");

    gpGame->day = 1;
    for (int hall = HALL_VILLAGE_ID; hall <= HALL_CAPITOL_ID; ++hall) {
        gpGame->week = hall - HALL_VILLAGE_ID + 1;
        smithy.set_mask(bitNumber[hall] | bitNumber[BLACKSMITH_ID]);
        Era::mondayMachines();
        check(Era::read(Era::MachineStock,2)==2*(hall-HALL_VILLAGE_ID+1),
              "each hall upgrade preserves unsold stock and the weekly delivery");
    }
    smithy.set_mask(bitNumber[BLACKSMITH_ID]);
    const int level = Era::read(Era::MachineLevel,3*second->id);
    Era::machineVisit(second,&smithy);
    check(Era::read(Era::MachineLevel,3*second->id)==level && Era::read(Era::MachineStock,2)==8,
          "a haunted smithy without a hall cannot sell or upgrade");

    NewfullMap& map = gpGame->worldMap;
    const int shape = map.ObjectTypes.size(), object = map.Objects.size();
    map.ObjectTypes.resize(shape + 1);
    map.ObjectTypes[shape].Width = map.ObjectTypes[shape].Height = 1;
    map.ObjectTypes[shape].TriggerMask.set(CObjectType::_getBitPos(0,0));
    map.Objects.resize(object + 1);
    map.Objects[object].TypeID = shape;
    map.Objects[object].x = map.Objects[object].y = 4;
    map.Objects[object].z = 0;
    NewmapCell* gate = map.cell(4,4,0);
    gate->type = WAR_MACHINE_FACTORY;
    gate->object_type_index = object;
    gate->is_trigger = true;
    const char* oldText = gQuickViewText[WAR_MACHINE_FACTORY];
    gQuickViewText[WAR_MACHINE_FACTORY] = "Factory";
    const eNetGameType protocol = iMPNetProtocol;
    iMPNetProtocol = MP_HOTSEAT;
    first->mapX = first->mapY = 4;
    first->mapZ = 0;
    check(Era::factory(first,type_point(4,4,0),false),"an empty factory still records a computer visit");
    gpGame->player[0].isHuman = gpGame->player[5].isHuman = gpGame->player[6].isHuman = true;
    gpGame->sMapHeader.teamInfo[5] = gpGame->sMapHeader.teamInfo[6] = 2;
    gpGame->sMapHeader.teamInfo[0] = 1;
    giCurPlayer = 0;
    check(!Era::factoryStock(gate),"player zero cannot see another team's factory stock");
    giCurPlayer = 5;
    check(Era::factoryStock(gate),"the factory's last visitor sees the stock");
    giCurPlayer = 6;
    check(Era::factoryStock(gate),"an ally sees the same stock in hotseat");
    gpGame->month = 2;
    gpGame->week = 1;
    Era::mondayMachines();
    check(!Era::factoryStock(gate),"Monday clears the previous visitor's stock information");
    iMPNetProtocol = protocol;
    gQuickViewText[WAR_MACHINE_FACTORY] = oldText;
}

// Stand in for the modal recruitment window. Keep actual quotes, selection
// counters, listener continuation, validation, equipment and payment live.
enum Selection { Moved, Replaced, Restocked, Switched, ChangedPurse, Removed, Buy, Decline, ThreeCards };
static int selection, opened;

static void selectStock(hero* h, const Era::StockOrder& quote, const int*, Era::StockSelection& panel)
{
    ++opened;
    if (selection==ThreeCards) {
        check(quote.slot==-1 && panel.available(0)==2 && panel.available(1)==2 && panel.available(2)==2,
              "three factory cards share the same 3000 gold");
        --panel.left[0];
        --panel.left[1];
        check(panel.available(0)==0 && panel.available(2)==1 && gpGame->player[0].resources[GOLD]==3000,
              "accepted lines reserve gold without changing the map wallet");
        --panel.left[2];
        return;
    }
    check(quote.slot==0 && quote.wallet.player==0 && quote.owner==0,"quote belongs to the actual visiting player");
    if (selection==Decline)
        return;
    check(panel.available(0)==3,"the smithy has three Ballistas to choose from");
    panel.left[0] -= 2;
    switch (selection) {
    case Moved: ++h->mapX; break;
    case Replaced: gpGame->townPool[0].occupyingHero = eHeroRion; break;
    case Restocked: Era::store(Era::MachineStock,0,4); break;
    case Switched: giCurPlayer = 5; break;
    case ChangedPurse: gpGame->player[0].resources[GOLD] -= 1; break;
    case Removed: gpGame->townPool[0].set_mask(bitNumber[HALL_TOWN_ID]); break;
    }
}

static void stock()
{
    void (*panel)(hero*,const Era::StockOrder&,const int*,Era::StockSelection&) = Era::chooseStock;
    Headless::replace(panel,selectStock);
    const eNetGameType protocol = iMPNetProtocol;
    iMPNetProtocol = MP_HOTSEAT;
    gpGame->player[5].isHuman = true;
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    hero* lead = gpGame->GetHero(eHeroHalon);
    lead->initialize(eHeroHalon);
    lead->playerOwner = city.playerOwner = city.id = 0;
    lead->Level = 12;
    city.townType = eTownCastle;
    city.garrisonHero = eHeroNone;
    gNeutralBuildingNames[BLACKSMITH_ID] = "Blacksmith";
    gpGame->day = gpGame->week = gpGame->month = 1;
    i32& gold = gpGame->player[0].resources[GOLD];
    for (selection=Moved; selection<=Buy; ++selection) {
        city.set_mask(bitNumber[HALL_TOWN_ID] | bitNumber[BLACKSMITH_ID]);
        city.occupyingHero = lead->id;
        lead->mapX = lead->mapY = 4;
        lead->mapZ = 0;
        giCurPlayer = 0;
        gold = 10000;
        Era::store(Era::MachineStock,0,3);
        opened = 0;
        check(Era::blacksmith(&city,lead,eCreatureBallista) && opened==1,
              "one recruitment window handles the initial click");
        if (selection!=Buy)
            check(!Era::machineAmount(lead,0) && gold==(selection==ChangedPurse ? 9999 : 10000) &&
                  Era::read(Era::MachineStock,0)==(selection==Restocked ? 4 : 3),
                  "a changed location, buyer, stock, viewer, purse or building cancels the entire order");
    }
    check(Era::machineAmount(lead,0)==2 && gold==7000 && Era::read(Era::MachineStock,0)==1,
          "one accepted line delivers two Ballistas and debits exactly 3000 gold");
    selection = Decline;
    Headless::silence();
    check(Era::blacksmith(&city,lead,eCreatureBallista) && opened==2 && Headless::said.size()==3 &&
          gold==4300 && Era::read(Era::MachineLevel,3*lead->id)==3 && Era::machineAmount(lead,0)==2,
          "three accepted upgrades cost 600, 900 and 1200 before the next stock selection");
    {
        TGzFile save("stock.gz","wb6");
        check(city.save(&save)==0 && lead->save(&save)==0 && Era::saveState(&save),
              "write the merchant, its visitor and their separate inventory records");
    }
    city.occupyingHero = eHeroNone;
    city.set_mask(0);
    Era::dropMachine(lead,0);
    Era::resetMachineHistory(lead->id);
    Era::store(Era::WorkshopCount,0,0);
    Era::store(Era::MachineStock,0,0);
    {
        TGzFile save("stock.gz","rb");
        check(city.load(&save,SAVE_FORMAT_WIDE_POOLS)==0 && lead->load(&save,SAVE_FORMAT_WIDE_POOLS)==0 &&
              Era::loadState(&save),"read the version 43 town and hero before the script trailer");
    }
    check(city.occupyingHero==lead->id && city.HasBuilding(BLACKSMITH_ID,true) &&
          Era::read(Era::MachineStock,0)==1 && Era::read(Era::WorkshopCount,0)==3 &&
          Era::read(Era::MachineLevel,3*lead->id)==3 && Era::machineAmount(lead,0)==2,
          "reloading preserves the visitor, unsold copy, daily limit, level and equipped quantity");
    ++gpGame->day;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(Era::blacksmith(&city,lead,eCreatureBallista) && opened==3 && Headless::answers.empty() &&
          gold==4300 && Era::read(Era::MachineLevel,3*lead->id)==3 && Era::read(Era::MachineStock,0)==1,
          "declining tomorrow's upgrade and purchase writes nothing");

    const type_point point(4,4,0);
    NewmapCell* gate = gpGame->get_cell(point);
    gate->type = WAR_MACHINE_FACTORY;
    gate->is_trigger = true;
    gpGame->day = 1;
    gpGame->week = 2;
    Era::mondayMachines();
    gold = 3000;
    selection = ThreeCards;
    check(Era::factory(lead,point,true) && opened==4 && !gold && Era::machineAmount(lead,0)==3 &&
          Era::machineAmount(lead,1)==1 && Era::machineAmount(lead,2)==1,
          "all three confirmed factory lines settle together with one debit");

    gpGame->player[5].isHuman = false;
    hero* buyer = gpGame->GetHero(eHeroCragHack);
    hero* late = gpGame->GetHero(eHeroSorsha);
    buyer->playerOwner = late->playerOwner = 5;
    buyer->mapX = buyer->mapY = late->mapX = late->mapY = 4;
    late->mapZ = buyer->mapZ = 0;
    i32& purse = gpGame->player[5].resources[GOLD];
    purse = 12000;
    check(Era::factory(buyer,point,false) && purse==9000 &&
          Era::machineAmount(buyer,0)==1 && Era::machineAmount(buyer,1)==1 && Era::machineAmount(buyer,2)==1,
          "the computer pays only for the three machines the previous buyer left");
    check(Era::factory(late,point,false) && purse==9000 && !Era::machineAmount(late,0) &&
          !Era::machineAmount(late,1) && !Era::machineAmount(late,2),
          "exhausted factory stock suppresses the ordinary second sale even to a rich buyer");
    iMPNetProtocol = protocol;
}

static void inactive()
{
    gpGame->townPool.resize(1);
    town& city = gpGame->townPool[0];
    city.townType = eTownCastle;
    city.id = city.playerOwner = 0;
    city.occupyingHero = eHeroHalon;
    city.garrisonHero = eHeroNone;
    city.set_mask(bitNumber[HALL_TOWN_ID] | bitNumber[BLACKSMITH_ID]);
    hero* buyer = gpGame->GetHero(eHeroHalon);
    buyer->playerOwner = 0;
    buyer->mapX = buyer->mapY = 4;
    buyer->mapZ = 0;
    NewmapCell* gate = gpGame->worldMap.cell(4,4,0);
    gate->type = WAR_MACHINE_FACTORY;
    gate->is_trigger = true;
    Era::firstMachines(0);
    Era::mondayMachines();
    check(!Era::read(Era::MachineStock,0) && !Era::blacksmith(&city,buyer,eCreatureBallista) &&
          !Era::factory(buyer,type_point(4,4,0),true),
          "the field Catapult option alone leaves both shops to the ordinary game");
}

static void field()
{
    TestBattle context;
    combatManager& battle = *context.battle;
    hero* lead = gpGame->GetHero(eHeroThorgrim);
    lead->playerOwner = 0;
    lead->Level = 10;
    lead->SSLevel[eSecSkillSiegeBallistics] = eMasteryExpert;
    battle.Heroes[0] = lead;
    army& engine = battle.Armies[0][0];
    Era::machineStart(battle);
    check(Era::deployMachine(engine,lead,eCreatureCatapult,0,0,0,119) &&
          engine.numTroops==3 && engine.origNumTroops==3 && engine.sMonInfo.hitPoints==250 &&
          engine.sMonInfo.numShots==8 && engine.can_shoot(NULL),
          "options 54 and 55 give one stack of three Catapults with eight shots at Expert Ballistics");
    engine.sMonInfo.numShots = 0;
    check(!engine.can_shoot(NULL),"an empty combined field stack cannot shoot");
    Era::collectMachines(battle,0);
    Era::store(Era::CatapultDisabled,lead->id,1);
    Era::machineStart(battle);
    check(Era::deployMachine(engine,lead,eCreatureCatapult,0,0,0,119) &&
          engine.numTroops==3 && engine.origNumTroops==3 && engine.sMonInfo.hitPoints==250,
          "disabling the level rule's deployment still allows option 55 to supply its stack");
    Era::collectMachines(battle,0);

    lead->SSLevel[eSecSkillFirstAid] = eMasteryNone;
    army& patient = battle.Armies[0][1];
    army& tent = battle.Armies[0][2];
    patient.Init(eCreaturePikeman,100,lead,COMBAT_ATTACKER,1,87,0);
    tent.Init(eCreatureFirstAidTent,1,lead,COMBAT_ATTACKER,2,153,-1);
    battle.numArmies[0] = 3;
    Era::machineStart(battle);
    SRand(55);
    const int power = 25+Random(1,25);
    for (int defense=249; defense<=250; ++defense) {
        lead->SetPrimarySkill(ePriSkillDefense,defense);
        patient.numTroops = 1;
        patient.residualDamage = 0;
        SRand(55);
        Era::battleAction(battle, Era::TurnBegins, &tent);
        const int expected = power+(defense==249 ? 249 : 0);
        check(Era::tentHeals(&patient)==expected &&
              patient.numTroops*10-patient.residualDamage==10+expected,
              "combined Tent power uses GEM's visible Defense including its reserved negative bytes");
    }
    Era::collectMachines(battle,0);
    battle.Heroes[0] = NULL;
}

} // namespace FixMachines
