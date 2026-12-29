// Advanced Classes, with regular equipment slots and town demolition disabled.
#include "era_creature_bank.h"
#include "era_window.h"

namespace FixRelics {

static void offers()
{
    hero leader;
    leader.initialize(eHeroCuthbert);
    leader.playerOwner=5;
    leader.Level=2;
    Era::resetCareer(leader.id);
    bool disabled[kNumSecSkills];
    int i;
    for (i=0; i<kNumSecSkills; ++i) {
        disabled[i]=gpGame->m_ssDisabled[i];
        gpGame->m_ssDisabled[i]=i!=eSecSkillArchery;
        Era::setRank(&leader,i,0);
    }
    Era::LevelPlan first(&leader,1,leader.Level);
    Era::prepareLevel(&leader,first);
    check(first.options[0]==eSecSkillArchery && first.options[1]==Era::GameOffer,
          "The only permitted new skill appears once in an Adventurer's offers");
    Era::setRank(&leader,eSecSkillArchery,1);
    gpGame->m_ssDisabled[eSecSkillArchery]=true;
    Era::LevelPlan next(&leader,1,leader.Level);
    Era::prepareLevel(&leader,next);
    check(next.options[0]==Era::GameOffer && next.options[1]==Era::GameOffer && next.levels[eSecSkillArchery]==1,
          "A forbidden skill already learned can still improve when no new skill is legal");
    for (i=0; i<kNumSecSkills; ++i)
        gpGame->m_ssDisabled[i]=disabled[i];
}

static void stores()
{
    hero& leader=*gpGame->GetHero(eHeroGem);
    leader.playerOwner=5;
    check(leader.equip_artifact(eArtifactCornucopia,eArtifactSlotAny) &&
          leader.add_to_backpack(eArtifactCornucopia) && leader.add_to_backpack(eArtifactCornucopia),
          "A hero wears one Cornucopia and carries two more");
    gpGame->player[0].isHuman=gpGame->player[0].isLocal=false;
    i32* stock=gpGame->player[5].resources;
    const i32 gems=stock[GEMS];
    Headless::silence();
    Era::careerMorning(0);
    check(stock[GEMS]==gems,"Packed items do not pay on day one");
    gpGame->day=2;
    Era::careerMorning(0);
    Era::careerMorning(5);
    check(stock[GEMS]==gems+10 && Headless::said.empty(),
          "A computer opening the day pays both packed Cornucopias once for the other player");
    gpGame->playerDead[0]=true;
    gpGame->day=3;
    Era::careerMorning(5);
    check(stock[GEMS]==gems+20,"The first surviving player handles the next day's packed income");
    gpGame->playerDead[0]=false;
    gpGame->player[0].isHuman=gpGame->player[0].isLocal=true;
    gpGame->day=1;
    leader.initialize(eHeroGem);
}

static void artifactHint()
{
    hero who;
    who.initialize(eHeroGier);
    who.playerOwner=0;
    check(who.equip_artifact(eArtifactSwordOfHellfire, eArtifactSlotRightHand) &&
          who.add_to_backpack(eArtifactSwordOfHellfire, 0) &&
          who.add_to_backpack(eArtifactShieldOfTheDamned, 1),
          "Carry one worn and one spare sword plus a packed shield");
    std::string text;
    const bool shown=Era::relicList(&who, eArtifactPendantOfSecondSight, text);
    const std::string sword=Era::colorTags("{~LightGreen}") + akArtifactTraits[eArtifactSwordOfHellfire].m_name;
    const std::string shield=Era::colorTags("{~Orange}") + akArtifactTraits[eArtifactShieldOfTheDamned].m_name;
    const std::string pendant=Era::colorTags("{~Grey}") + akArtifactTraits[eArtifactPendantOfSecondSight].m_name;
    check(shown && text.find(sword)<text.find(shield) && text.find(shield)<text.find(pendant) &&
          text.find(pendant)!=std::string::npos,
          "The last set piece lists the worn sword before the packed shield and missing pendant");
}

static void removeItems()
{
    hero who;
    who.initialize(eHeroGier);
    who.playerOwner=0;
    int attack=who.GetStoredPrimarySkill(ePriSkillAttack);
    check(who.equip_artifact(eArtifactAngelicAlliance,eArtifactSlotAny) &&
          who.GetStoredPrimarySkill(ePriSkillAttack)>attack &&
          !who.can_equip_artifact(eArtifactHelmOfHeavenlyEnlightenment,eArtifactSlotHead),
          "An assembled Angelic Alliance grants Attack and reserves the helmet slot");
    Era::Inventory before;
    Era::snapshotInventory(before,who);
    int slot=0;
    while (slot<kNumArtifactSlots && before.body[slot]!=eArtifactAngelicAlliance)
        ++slot;
    const int assembled=who.GetStoredPrimarySkill(ePriSkillAttack);
    check(slot<kNumArtifactSlots && who.canReplaceArtifactInSlot(eArtifactAngelicAlliance,slot) &&
          Era::matchesInventory(before,who) && who.GetStoredPrimarySkill(ePriSkillAttack)==assembled &&
          !who.can_equip_artifact(eArtifactHelmOfHeavenlyEnlightenment,eArtifactSlotHead),
          "A combination preview frees only its own trial locks and preserves the equipped item");
    check(Era::takeArtifact(&who,eArtifactAngelicAlliance,true) &&
          who.GetStoredPrimarySkill(ePriSkillAttack)==attack &&
          who.can_equip_artifact(eArtifactHelmOfHeavenlyEnlightenment,eArtifactSlotHead),
          "Taking a worn combination removes the component bonuses and locks");
    type_artifact haste(eSpellTailWind), bolt(eSpellMagicBolt);
    check(who.equip_artifact(haste,eArtifactSlotMisc1) &&
          who.add_to_backpack(bolt) && who.add_to_backpack(haste) &&
          Era::takeArtifact(&who,haste,false) && who.get_backpack(1).type==eArtifactNone &&
          who.get_backpack(0).spell==eSpellMagicBolt && who.get_artifact(eArtifactSlotMisc1).spell==eSpellTailWind,
          "Backpack first takes only the requested scroll spell");
    check(who.add_to_backpack(haste) && Era::takeArtifact(&who,haste,true) &&
          who.get_artifact(eArtifactSlotMisc1).type==eArtifactNone && who.get_backpack(1).spell==eSpellTailWind,
          "Worn first leaves an identical scroll in the backpack");
    who.clearBackpackSlot(0);
    Era::snapshotInventory(before,who);
    check(before.body[eArtifactSlotMisc1]==-1 && before.pack[0]==-1 &&
          before.pack[1]==eArtifactSpellScroll && before.packSpells[1]==eSpellTailWind &&
          Era::matchesInventory(before,who),"Inventory preserves absolute positions after a gap");
    who.clearBackpackSlot(1);
    check(who.add_to_backpack(bolt,1) && !Era::matchesInventory(before,who),
          "A replacement scroll in the same slot invalidates the previous inventory");
}

static void tomes(int owner)
{
    hero mage;
    mage.initialize(eHeroGier);
    mage.playerOwner=owner;
    const int power=mage.GetStoredPrimarySkill(ePriSkillPower);
    const int knowledge=mage.GetStoredPrimarySkill(ePriSkillKnowledge);
    check(mage.equip_artifact(eArtifactTomeOfFireMagic,eArtifactSlotMisc1) &&
          mage.equip_artifact(eArtifactTomeOfAirMagic,eArtifactSlotMisc2) &&
          mage.GetStoredPrimarySkill(ePriSkillPower)==power+3 &&
          mage.GetStoredPrimarySkill(ePriSkillKnowledge)==knowledge+3,
          "The second distinct Tome grants three Power and Knowledge");
    check(mage.add_to_backpack(eArtifactTomeOfFireMagic) &&
          mage.equip_artifact(eArtifactTomeOfFireMagic,eArtifactSlotMisc3) &&
          mage.get_artifact(eArtifactSlotMisc1).type==eArtifactNone &&
          mage.get_artifact(eArtifactSlotMisc3).type==eArtifactTomeOfFireMagic &&
          mage.get_backpack(0).type==eArtifactTomeOfFireMagic &&
          mage.get_backpack(1).type==eArtifactTomeOfFireMagic &&
          mage.GetStoredPrimarySkill(ePriSkillPower)==power+3 &&
          mage.GetStoredPrimarySkill(ePriSkillKnowledge)==knowledge+3,
          "A spare Tome stays packed when the incoming copy replaces a worn Tome");
    for (int i=2; i<HERO_BACKPACK_CAPACITY; ++i)
        mage.add_to_backpack(eArtifactCentaursAxe);
    check(!mage.can_equip_artifact(eArtifactTomeOfFireMagic,eArtifactSlotMisc1) &&
          !mage.equip_artifact(eArtifactTomeOfFireMagic,eArtifactSlotMisc1) &&
          mage.get_artifact(eArtifactSlotMisc3).type==eArtifactTomeOfFireMagic &&
          Era::carried(&mage,eArtifactTomeOfFireMagic)==3,
          "A full pack rejects a forced replacement before accepting a drop");
    mage.clearBackpackSlot(17);
    check(mage.equip_artifact(eArtifactTomeOfFireMagic,eArtifactSlotMisc1) &&
          mage.get_backpack(17).type==eArtifactTomeOfFireMagic &&
          Era::carried(&mage,eArtifactTomeOfFireMagic)==4,
          "The displaced Tome fills an interior hole without consuming the spares");
    Era::FieldSkills combat;
    combat.begin(&mage,NULL,&mage.heroArmy,NULL,false);
    check(mage.equip_artifact(eArtifactTomeOfWaterMagic,eArtifactSlotMisc4) &&
          mage.GetStoredPrimarySkill(ePriSkillPower)==power+8,
          "Battle loot grants the new set threshold immediately");
    combat.reward(&mage,NULL,0,false);
    mage.remove_artifact(eArtifactSlotMisc4);
    mage.remove_artifact(eArtifactSlotMisc2);
    check(mage.GetStoredPrimarySkill(ePriSkillPower)==power &&
          mage.GetStoredPrimarySkill(ePriSkillKnowledge)==knowledge,
          "Removing looted and replaced Tomes deducts only the earned bonuses");
}

static void artifactWeek()
{
    const int week=Era::read(Era::CurrentMagicWeek,0);
    Era::store(Era::CurrentMagicWeek,0,35);
    hero left,right;
    left.initialize(eHeroGier);
    right.initialize(eHeroGem);
    left.playerOwner=0;
    right.playerOwner=5;
    left.SetPrimarySkill(ePriSkillPower,10);
    right.SetPrimarySkill(ePriSkillPower,10);
    check(left.equip_artifact(eArtifactRibCage,eArtifactSlotTorso) &&
          left.add_to_backpack(eArtifactTitansCuirass) &&
          right.equip_artifact(eArtifactTomeOfFireMagic,eArtifactSlotMisc1) &&
          right.equip_artifact(eArtifactTomeOfAirMagic,eArtifactSlotMisc2) &&
          right.equip_artifact(eArtifactTomeOfWaterMagic,eArtifactSlotMisc3) &&
          left.GetPrimarySkill(ePriSkillPower)==12 && right.GetPrimarySkill(ePriSkillPower)==18,
          "The Rib Cage grants two Power and the three Tomes grant eight before combat");
    hero copy=left;
    TestBattle match;
    combatManager& battle=*match.battle;
    battle.Heroes[0]=&left;
    battle.Heroes[1]=&right;
    for (int attempt=0; attempt<2; ++attempt) {
        battle.bBattleOver=0;
        Era::BattleEquipment equipment(&left,&right,&battle);
        Era::Adventurer view={0};
        Era::adventurer(&left,view);
        check(left.GetPrimarySkill(ePriSkillPower)==14 && view.primary[ePriSkillPower]==14 &&
              right.GetPrimarySkill(ePriSkillPower)==26 && copy.GetPrimarySkill(ePriSkillPower)==12,
              "Artifact week doubles only the combatants' equipped Power once per attempt");
        check(left.GetStoredPrimarySkill(ePriSkillPower)==12 && right.GetAdventurePrimarySkill(ePriSkillPower)==18 &&
              right.GetStoredPrimarySkill(ePriSkillPower)==18,
              "Neither the defender's restoration value nor the saved skills include the battle bonus");
        battle.bBattleOver=1;
        check(left.GetPrimarySkill(ePriSkillPower)==12 && right.GetPrimarySkill(ePriSkillPower)==18,
              "The combat bonus expires before victory rewards and loot");
    }
    left.remove_artifact(eArtifactSlotTorso);
    right.remove_artifact(eArtifactSlotMisc1);
    right.remove_artifact(eArtifactSlotMisc2);
    right.remove_artifact(eArtifactSlotMisc3);
    check(right.equip_artifact(eArtifactAngelicAlliance,eArtifactSlotAny),
          "An AI defender equips an assembled Angelic Alliance");
    const int equipped=right.GetPrimarySkill(ePriSkillPower);
    {
        Era::BattleEquipment estimate(&left,&right,NULL);
        check(left.GetPrimarySkill(ePriSkillPower)==10 && equipped>10 &&
              right.GetPrimarySkill(ePriSkillPower)==10+2*(equipped-10),
              "An AI estimate counts the combination components and ignores a packed cuirass");
    }
    check(right.GetPrimarySkill(ePriSkillPower)==equipped,
          "Finishing the estimate restores ordinary Power without touching the equipment");
    right.SetPrimarySkill(ePriSkillPower,Era::primaryCap()-1);
    {
        Era::BattleEquipment estimate(NULL,&right,NULL);
        check(right.GetPrimarySkill(ePriSkillPower)==Era::primaryCap(),
              "The equipment bonus respects the active Power cap");
    }
    Era::store(Era::CurrentMagicWeek,0,34);
    {
        Era::BattleEquipment ordinary(&left,&right,NULL);
        check(right.GetPrimarySkill(ePriSkillPower)==Era::primaryCap()-1,
              "Other weeks leave the combatants' Power unchanged");
    }
    Era::store(Era::CurrentMagicWeek,0,week);
}

static void persistentBonuses()
{
    hero lead;
    lead.initialize(eHeroGier);
    lead.playerOwner=0;
    check(lead.equip_artifact(eArtifactSandalsOfTheSaint,eArtifactSlotFeet) &&
          lead.equip_artifact(eArtifactCelestialNecklaceOfBliss,eArtifactSlotNeck) &&
          lead.equip_artifact(eArtifactSwordOfJudgement,eArtifactSlotRightHand) &&
          lead.equip_artifact(eArtifactLionsShieldOfCourage,eArtifactSlotLeftHand) &&
          lead.equip_artifact(eArtifactHelmOfHeavenlyEnlightenment,eArtifactSlotHead) &&
          lead.equip_artifact(eArtifactArmorOfWonder,eArtifactSlotTorso) &&
          lead.moraleBonus==1,"Six Angelic pieces include the five-piece morale bonus once");
    lead.add_to_backpack(TArtifact(168));
    lead.moraleBonus+=2;
    lead.luckBonus=2;
    lead.ApplyBattleWinTemps();
    hero* sides[2]={&lead,NULL};
    Era::battleOwners(&lead,NULL);
    Era::setPrizes(sides,false,0);
    check(lead.moraleBonus==1 && !lead.luckBonus,
          "A battle clears temporary bonuses and ignores the packed Surcoat");
    lead.remove_artifact(eArtifactSlotTorso);
    lead.ApplyBattleLossTemps();
    check(lead.moraleBonus==1 && !lead.luckBonus,"Five Angelic pieces keep morale after another battle");
    lead.remove_artifact(eArtifactSlotFeet);
    check(!lead.moraleBonus,"Removing the fifth piece after battle returns morale to baseline");
    check(lead.equip_artifact(eArtifactBadgeOfCourage,eArtifactSlotMisc1) &&
          lead.add_to_backpack(eArtifactBadgeOfCourage) &&
          lead.equip_artifact(eArtifactBadgeOfCourage,eArtifactSlotMisc2) &&
          lead.get_artifact(eArtifactSlotMisc1).type==eArtifactNone &&
          Era::carried(&lead,eArtifactBadgeOfCourage)==3,
          "Replacing a human hero's Badge saves every spare");
    lead.playerOwner=5;
    check(lead.equip_artifact(eArtifactBadgeOfCourage,eArtifactSlotMisc1) &&
          lead.get_artifact(eArtifactSlotMisc2).type==eArtifactBadgeOfCourage &&
          Era::wornOnce(&lead,eArtifactBadgeOfCourage),
          "Two Badges on a computer hero grant their nonstacking bonus");
    lead.playerOwner=0;
    check(lead.canReplaceArtifactInSlot(eArtifactCrestOfValor,eArtifactSlotMisc2) &&
          lead.get_artifact(eArtifactSlotMisc1).type==eArtifactBadgeOfCourage &&
          lead.get_artifact(eArtifactSlotMisc2).type==eArtifactBadgeOfCourage,
          "A slot preview leaves both inherited Badges in place");
    check(akArtifactTraits[eArtifactEndlessPurseOfGold].m_class==ArtifactClassMinor &&
          akArtifactTraits[eArtifactEndlessBagOfGold].m_class==ArtifactClassMinor &&
          akArtifactTraits[eArtifactBadgeOfCourage].m_class==ArtifactClassMinor,
          "The Bag, Purse and Badge all enter the minor pool");
}

static void battleRewards()
{
    hero lead;
    lead.initialize(eHeroGier);
    lead.playerOwner=0;
    lead.Level=10;
    Era::resetCareer(lead.id);
    gpCurPlayer->isLocal=gpCurPlayer->isHuman=false;
    gpCurPlayer->resources[GOLD]=100;
    gpGame->player[1].resources[GOLD]=70;
    check(lead.equip_artifact(eArtifactStatesmansMedal,eArtifactSlotNeck),
          "A computer attacker wears the Statesman's Medal");
    Era::store(Era::BankFight,0,1);
    Era::store(Era::BattleOwner,0,6);
    Era::store(Era::BattleOwner,1,7);
    Era::FieldSkills combat;
    combat.begin(&lead,NULL,&lead.heroArmy,NULL,false);
    combat.reward(&lead,NULL,0,false);
    check(Era::read(Era::BattleOwner,0)==0 && Era::read(Era::BattleOwner,1)==-1 &&
          Era::careerValue(lead.id,Era::BattlesWon)==1,
          "The computer receives credit on the first battle after another player");
    check(gpCurPlayer->resources[GOLD]==100 && !Era::careerValue(lead.id,Era::ChambersTaken),
          "An old bank flag cannot turn a field battle into a bank");
    NewmapCell tile;
    tile.type=CREATURE_BANK;
    tile.objectIndex=0;
    {
        class Era::BankFight fight(&tile);
        combat.begin(&lead,NULL,&lead.heroArmy,NULL,false);
        combat.reward(&lead,NULL,0,false);
        check(gpCurPlayer->resources[GOLD]==3100 && gpGame->player[1].resources[GOLD]==70 &&
              Era::careerValue(lead.id,Era::ChambersTaken)==1,
              "A level ten Medal wearer receives 3000 gold for the bank and blue receives nothing");
        Era::bankPrizes(&lead,false,1);
        lead.playerOwner=1;
        Era::bankPrizes(&lead,false,0);
        lead.playerOwner=0;
        check(gpCurPlayer->resources[GOLD]==3100 && gpGame->player[1].resources[GOLD]==70 &&
              Era::careerValue(lead.id,Era::ChambersTaken)==1,
              "A lost bank and a changed owner earn no Medal or chamber");
    }
    Era::bankPrizes(&lead,false,0);
    check(gpCurPlayer->resources[GOLD]==3100 && Era::careerValue(lead.id,Era::ChambersTaken)==1,
          "Leaving the bank ends its Medal eligibility");
    check(lead.equip_artifact(eArtifactDiplomatsRing,eArtifactSlotLeftRing) &&
          lead.equip_artifact(eArtifactDiplomatsRing,eArtifactSlotRightRing) &&
          lead.equip_artifact(eArtifactAmbassadorsSash,eArtifactSlotShoulders),
          "Two worn rings complete a single set with the Medal and Sash");
    {
        class Era::BankFight fight(&tile);
        Era::bankPrizes(&lead,false,0);
    }
    check(gpCurPlayer->resources[GOLD]==9100 && gpGame->player[1].resources[GOLD]==70,
          "Two rings preserve the doubled Medal award of 6000 gold");
    lead.remove_artifact(eArtifactSlotLeftRing);
    lead.remove_artifact(eArtifactSlotRightRing);
    lead.remove_artifact(eArtifactSlotShoulders);
    check(lead.equip_artifact(eArtifactCornucopia,eArtifactSlotAny),"A surviving attacker can wear a Cornucopia");
    i32 balance[NUM_RESOURCES];
    memcpy(balance,gpCurPlayer->resources,sizeof(balance));
    Era::setRank(&lead,eSecSkillEstates,1);
    combat.begin(&lead,NULL,&lead.heroArmy,NULL,true);
    lead.playerOwner=-1;
    combat.reward(&lead,NULL,1,true);
    check(!memcmp(balance,gpCurPlayer->resources,sizeof(balance)),
          "A defeated hero cannot give Cornucopia or Estates rewards to the current player");
    gpCurPlayer->isLocal=gpCurPlayer->isHuman=true;
}

enum MarketChoice { CancelVisit, MarkerPreview, BuyBlow, SwapOnBlow };
static MarketChoice marketChoice;
static town* marketTown;
static int opened;

static void marketSound(const char* sound,int,int)
{
    if (marketChoice==SwapOnBlow && !strncmp(sound,"wood ",5))
        marketTown->occupyingHero=eHeroGem;
}

static bool marketClicks(int kind,Era::WindowState& state,Era::WindowDriver* driver)
{
    if (kind!=Era::WindowKindTimeMarket || !driver)
        return false;
    ++opened;
    check(state.subject==marketTown->occupyingHero && state.player==marketTown->playerOwner,
          "The Market of Time opens for the current visiting hero");
    Era::Window e={0};
    static Era::WindowResult r;
    e.window=kind;
    const int buttons[]={0,30722,10,5,30722};
    const int count=marketChoice==CancelVisit ? 1 : marketChoice==MarkerPreview ? 4 : 5;
    for (int i=0; i<count; ++i) {
        memset(&r,0,sizeof(r));
        e.item=buttons[i];
        e.action=!i ? Era::WindowActionOpen : i==2 ? Era::WindowActionPress : Era::WindowActionRelease;
        if (i==4) {
            for (int seed=0; seed<100; ++seed) {
                SRand(seed);
                if (Random(0,2)==2) {
                    SRand(seed);
                    break;
                }
            }
        }
        driver->answer(e,r);
    }
    if (marketChoice==SwapOnBlow)
        check(r.close==Era::WindowCloseCancel,"A swap during the paid action closes the market");
    else {
        memset(&r,0,sizeof(r));
        e.action=Era::WindowActionRelease;
        e.item=30721;
        driver->answer(e,r);
        check(r.close==Era::WindowCloseCancel,"Cancel closes the market");
    }
    return false;
}

static void market()
{
    bool (*show)(int,Era::WindowState&,Era::WindowDriver*)=Era::showWindow;
    Headless::replace(show,marketClicks);
    Headless::replace(launch_sample,marketSound);
    town city;
    marketTown=&city;
    city.id=0;
    city.playerOwner=0;
    city.occupyingHero=eHeroGem;
    hero* first=gpGame->GetHero(eHeroGem);
    hero* next=gpGame->GetHero(eHeroCuthbert);
    hero* unrelated=gpGame->GetHero(eHeroGier);
    first->playerOwner=next->playerOwner=unrelated->playerOwner=0;
    const int skill=eSecSkillPathfinding;
    Era::setRank(first,skill,2);
    Era::setRank(next,skill,2);
    Era::setRank(unrelated,skill,2);
    i32& gold=gpGame->player[0].resources[GOLD];
    gold=5000;
    Era::store(Era::MarketHero,0,eHeroGier);
    check(!Era::engine().demolition,"The market profile permits ordinary marketplace help");
    marketChoice=CancelVisit;
    check(!Era::timeMarket(city) && gold==5000,"Cancel before choosing a skill permits ordinary market help");
    marketChoice=MarkerPreview;
    check(Era::timeMarket(city) && gold==5000 && Era::skillRank(first,skill)==2,
          "A marked skill preview handles the click without a charge");
    marketChoice=BuyBlow;
    check(Era::timeMarket(city) && gold==4000 && Era::skillRank(first,skill)==1 &&
          Era::skillRank(unrelated,skill)==2,"The first visitor buys a blow without changing hero zero");
    city.occupyingHero=eHeroCuthbert;
    Era::store(Era::MarketHero,0,eHeroGem);
    check(Era::timeMarket(city) && gold==3000 && Era::skillRank(next,skill)==1 &&
          Era::skillRank(first,skill)==1,"The next visit charges the new hero despite a stale cache");
    marketChoice=SwapOnBlow;
    check(Era::timeMarket(city) && gold==3000 && Era::skillRank(next,skill)==1 &&
          Era::skillRank(first,skill)==1 && city.occupyingHero==eHeroGem,
          "Changing the visitor during a blow prevents the charge and rank loss");
    first->playerOwner=5;
    check(!Era::timeMarket(city) && opened==5,"The market refuses an enemy visitor");
    city.occupyingHero=eHeroNone;
    check(!Era::timeMarket(city) && opened==5,"An empty visiting slot never opens a market");
    marketTown=NULL;
}

static int discovery=15, artifactDraws;

static int __cdecl find(int,int)
{
    return discovery;
}

static int treasure(int)
{
    ++artifactDraws;
    return eArtifactCentaursAxe;
}

static void scouting()
{
    Headless::replace(Era::randomApart,find);
    Headless::replace(Era::randomArtifact,treasure);
    hero& scout=*gpGame->GetHero(eHeroGier);
    scout.initialize(eHeroGier);
    scout.playerOwner=0;
    scout.mapX=14;
    scout.mapY=15;
    scout.mapZ=0;
    type_point step(15,15,0);
    gpGame->get_cell(step)->is_trigger=false;
    gpGame->get_cell(step)->IsBlocked=false;
    static unsigned short seen[36*36];
    unsigned short* surface=mapExtra;
    mapExtra=seen;
    Era::resetCareer(scout.id);
    Era::setRank(&scout,eSecSkillScouting,1);
    for (int i=0; i<HERO_BACKPACK_CAPACITY; ++i)
        scout.add_to_backpack(eArtifactDiplomatsRing);
    int seed;
    for (seed=0; seed<100; ++seed) {
        SRand(seed);
        if (Random(0,1)==1)
            break;
    }
    Headless::silence();
    SRand(seed);
    Era::scoutStep(&scout,step);
    check(!artifactDraws && Headless::said.empty() && scout.get_number_in_backpack(true)==HERO_BACKPACK_CAPACITY,
          "A full backpack preserves the Scouting treasure pool and shows no false award");
    scout.clearBackpackSlot(31);
    SRand(seed);
    Era::scoutStep(&scout,step);
    check(artifactDraws==1 && Headless::said.size()==1 && scout.get_backpack(31).type==eArtifactCentaursAxe,
          "Scouting fills an interior gap before announcing the treasure");

    gpCurPlayer->isLocal=gpCurPlayer->isHuman=false;
    scout.heroArmy.Initialize();
    for (int slot=0; slot<7; ++slot)
        scout.heroArmy.Add(eCreaturePikeman,5,slot);
    discovery=5;
    Headless::silence();
    Era::scoutStep(&scout,step);
    const int first=scout.heroArmy.numTroops[0], growth=akCreatureTypeTraits[eCreaturePikeman].growthRate;
    check(first>=5+growth && first<=7+growth && first>5 && Headless::said.empty(),
          "Computer scouts add the free band to an existing stack without opening a dialog");
    discovery=17;
    Era::scoutStep(&scout,step);
    check(scout.heroArmy.numTroops[0]>=first+growth && scout.heroArmy.numTroops[0]<=first+growth+2 &&
          Headless::said.empty(),"The second type of free band also joins a computer scout");
    scout.heroArmy.numTroops[0]=INT_MAX;
    Era::scoutStep(&scout,step);
    check(scout.heroArmy.numTroops[0]==INT_MAX,"A free band cannot wrap a full stack");
    scout.heroArmy.Initialize();
    gpCurPlayer->isLocal=gpCurPlayer->isHuman=true;
    mapExtra=surface;
}

} // namespace FixRelics

static void checkFixRelics()
{
    giCurPlayer=giThisGamePos=0;
    gpCurPlayer=&gpGame->player[0];
    gpCurPlayer->isLocal=gpCurPlayer->isHuman=true;
    Era::careerRates();
    FixRelics::offers();
    FixRelics::stores();
    FixRelics::artifactHint();
    FixRelics::removeItems();
    FixRelics::tomes(0);
    FixRelics::tomes(5);
    FixRelics::artifactWeek();
    FixRelics::persistentBonuses();
    FixRelics::battleRewards();
    FixRelics::scouting();
    FixRelics::market();
}
