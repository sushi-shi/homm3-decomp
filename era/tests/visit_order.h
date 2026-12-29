#include "era_visits.h"
#include "era_rematch.h"

namespace VisitChecks {

static NewmapCell& place(int x, int subtype)
{
    NewmapCell& cell = *gpGame->worldMap.cell(x,5,0);
    cell.type = Era::AbyssPlace;
    cell.objectIndex = subtype;
    cell.is_trigger = 1;
    cell.object_type_index = x;
    cell.extraInfo = 0;
    return cell;
}

static int lessonAt(hero& actor, int x)
{
    NewmapCell& cell = place(x,0);
    cell.type = TRAINING_GROUNDS;
    return Era::adventureExperience(actor,cell,type_point(x,5,0),true);
}

static void orderedLessons(hero& actor)
{
    actor.TrainingGroundFlags = 0;
    check(lessonAt(actor,8) == 1000, "A stone pays its base amount when every rule passes");
    check(lessonAt(actor,9) == 10000000, "A script can award the exact experience cap");
    Headless::expectedReport = "visit_after onAdventureQuery: experience outside 0 to 10000000";
    check(lessonAt(actor,10) == 1120 && Headless::expectedReport.empty(),
          "An excessive reward keeps the previous listener's amount");
    Headless::expectedReport = "visit_first onAdventureQuery: experience outside 0 to 10000000";
    check(lessonAt(actor,11) == 2000 && Headless::expectedReport.empty(),
          "A rejected negative reward leaves the next listener the original amount");
    check(lessonAt(actor,12) == 2240, "Stone rules add and multiply in priority order");
}

static void orderedResidents()
{
    generator home;
    home.mapX = 8;
    home.mapY = 6;
    home.mapZ = 0;
    home.genClass = CREATURE_GENERATOR_1;
    home.genType = 0;
    home.type[0] = eCreaturePikeman;
    home.population[0] = 14;
    home.guards.Initialize();
    const Era::SiteScan early(Era::SiteStageReplace);
    const Era::SiteScan late(Era::SiteStageSettle);
    check(!early.selected(CREATURE_GENERATOR_1) && late.selected(CREATURE_GENERATOR_1) &&
          !late.selected(TREASURE_CHEST), "Only the selected stage and types receive setup actions");
    late.residents(home);
    check(home.population[0] == 32767 && home.guards.armies[0] == eCreatureHalberdier &&
          home.guards.numTroops[0] == 10, "The first valid setup applies guards and maximum stock together");
    home.mapX = 9;
    home.population[0] = 14;
    home.guards.Initialize();
    Headless::expectedReport = "visit_first onMapSite: incompatible setup action, guards or stock";
    late.residents(home);
    check(Headless::expectedReport.empty() && home.population[0] == 15 && !home.guards.HasCreatures(),
          "Rejected stock leaves the original guards and population for the next rule");
}

static int changedShelf(const char* text, const std::vector<type_dialog_resource>& pictures,
                        int type, const char (*labels)[24], Era::PictureLayout layout)
{
    Era::store(Era::MarketSpell, 1, 0);
    return Headless::onPictures(text,pictures,type,labels,layout);
}

static void stalePurchase(hero& buyer)
{
    const type_point p(8,5,0);
    NewmapCell& cell = place(8,Era::SpellMarket);
    buyer.clearArtifactSlot(eArtifactSlotSpellbook);
    buyer.equip_artifact(eArtifactSpellbook,eArtifactSlotSpellbook);
    buyer.SSLevel[eSecSkillWisdom] = eMasteryAdvanced;
    buyer.clear_spellbook();
    i32& gold = gpGame->player[0].resources[GOLD];
    gold = 2000;
    Era::store(Era::MarketSpell,0,1 + eSpellChainLightning);
    Era::store(Era::MarketSpell,1,1 + eSpellMeteorShower);
    Maps::PlaceTexts texts("{\"RMG\":{\"objectGeneration\":{\"144\":{\"12\":{\"name\":\"Market\","
                           "\"text\":{\"visit\":\"Choose\"}}}}}}");
    // Selecting the first spell must fail even if only the other shelf changed.
    Headless::replace(Era::askPictures,changedShelf);
    Headless::expectedReport = "engine_visits onAdventureUse: spell or shelf changed";
    Era::AdventureVisit purchase(buyer,cell,p,true);
    const bool native = purchase.use();
    Headless::replace(Era::askPictures,Headless::onPictures);
    check(!native && Headless::expectedReport.empty() && gold == 2000 &&
          !buyer.is_in_spellbook(eSpellChainLightning) && !Era::visitedMarket(&cell,&buyer) &&
          Era::marketSpell(&cell,0) == eSpellChainLightning && Era::marketSpell(&cell,1) == eSpellNone,
          "Changing the other shelf while the dialog is open invalidates the whole sale");
    Era::AdventureVisit retry(buyer,cell,p,true);
    check(!retry.use() && !gold && buyer.is_in_spellbook(eSpellChainLightning) && Era::visitedMarket(&cell,&buyer),
          "A fresh choice after a rejected sale can buy the remaining stock");
}

} // namespace VisitChecks

static void checkVisitOrder()
{
    using namespace VisitChecks;
    loadEmptySurface();
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    gpGame->playerDead[0] = gpGame->playerDead[1] = false;
    hero& actor = Maps::freshHero(5,0);
    {
        NewmapCell scholar;
        scholar.type = SCHOLAR;
        scholar.objectIndex = 0;
        Era::setFate(&actor,Era::ScholarForbidden,0,1);
        Headless::silence();
        check(!Era::barred(&actor,&scholar,true) && Headless::said.empty(),
              "A higher-priority access answer can permit a cursed hero");
        actor.playerOwner = 1;
        const Era::VisitCurses restrictions(&actor);
        const type_point closed(12,5,0), open(13,5,0);
        check(restrictions.blocked(actor,scholar,&closed,false) &&
              !restrictions.blocked(actor,scholar,&open,false) && Headless::said.empty() &&
              !Era::barred(&actor,&scholar,true,&open) && Era::barred(&actor,&scholar,true,&closed) &&
              Headless::heard("Only the red player"),
              "AI planning and entry distinguish two Scholars and only the visit explains a ban");
        Era::liftFates(&actor);
        check(!Era::barred(&actor,&scholar,false,&closed),
              "A curse lifted after AI planning cannot prevent the live visit");
        actor.playerOwner = 0;
    }
    i32* resources = gpCurPlayer->resources;
    resources[GOLD] = resources[WOOD] = resources[MERCURY] = 0;
    Era::store(Era::Mithril,0,1);
    const type_point p(5,5,0);
    NewmapCell& cell = place(5,Era::Colosseum);
    Headless::silence();
    Era::adventureHint(&actor,&cell,p,false);
    check(!strcmp(gText,"A special lesson") && Era::adventureValue(actor,cell,p) == 77 && !resources[GOLD],
          "A custom query can replace the hint and destination value without paying the visitor");
    {
        Era::AdventureVisit visit(actor,cell,p,true);
        check(visit.enter() && resources[GOLD] == 10 && resources[WOOD] == 1,
              "Enter priority overrides profile order and each listener reads the updated wallet");
        {
            Era::AdventureVisit nested(actor,place(6,Era::Gazebo),type_point(6,5,0),true);
            check(!nested.enter(), "Entering a second place while visiting the first reports a nested visit");
            Era::keepState(false);
            Era::keepState(true);
            nested.finish();
            check(resources[MERCURY] == 1, "After a nested retry the surviving visitor can still finish");
        }
        hero* live = NULL;
        NewmapCell* target = NULL;
        check(!visit.refresh(live,target), "The abandoned attempt cannot use its old authority");
        cell.extraInfo = 1;
        check(!visit.resume(live,target), "A different numbered site cannot resume the outer visit");
        cell.extraInfo = 0;
        check(visit.resume(live,target) && live == &actor && target == &cell,
              "The same visitor can take a fresh offer after the nested battle");
        Headless::expectedReport = "visit_first onAdventureUse: visitor, payment or reward changed";
        check(!visit.use() && Headless::expectedReport.empty() && !resources[GOLD] && !resources[WOOD] &&
              !Era::read(Era::Mithril,0) && actor.heroArmy.numTroops[0] == 12 && Headless::said.size() == 1,
              "An unaffordable wood debit rejects the whole first grant before a mixed payment and troop grant");
        visit.finish();
        check(resources[GOLD] == 7 && resources[MERCURY] == 1,
              "End sees the selected ID, committed army and private memory and skips a rejected memory edit");
    }
    {
        Era::AdventureVisit guard(actor,place(7,Era::Gazebo),type_point(7,5,0),false,true);
        check(!guard.enter(),"An adjacent encounter keeps its own origin");
        guard.finish();
        check(resources[MERCURY] == 2,"A refused adjacent encounter reaches End once");
    }
    {
        Era::AdventureVisit transferred(actor,cell,p,false);
        actor.playerOwner = 1;
        hero* live = NULL;
        NewmapCell* target = NULL;
        check(!transferred.enter() && !transferred.use() && !transferred.resume(live,target),
              "A transfer invalidates the original visitor");
        transferred.finish();
        check(resources[GOLD] == 7 && !resources[WOOD],"An invalidated visitor cannot collect an End reward");
        actor.playerOwner = 0;
    }
    stalePurchase(actor);
    orderedLessons(actor);
    orderedResidents();
}
