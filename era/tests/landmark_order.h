namespace LandmarkOrder {

static NewmapCell& place(int x)
{
    NewmapCell& cell = *gpGame->worldMap.cell(x,5,0);
    cell.type = PYRAMID;
    cell.objectIndex = 91;
    cell.is_trigger = true;
    cell.object_type_index = x;
    cell.extraInfo = 0;
    cell.set_pyramid(true,eSpellSummonBoat);
    return cell;
}

static void replaceBridge(TNormalDialogInfo info)
{
    gpGame->worldMap.cell(7,5,0)->object_type_index = 20;
    Headless::onDialog(info);
}

static bool use(hero& actor, int x)
{
    Era::AdventureVisit visit(actor,place(x),type_point(x,5,0),true);
    return visit.enter() && !visit.use();
}

} // namespace LandmarkOrder

static void checkLandmarkOrder()
{
    loadEmptySurface();
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    gpGame->playerDead[0] = false;
    hero& actor = Maps::freshHero(5,0);
    i32& gold = gpCurPlayer->resources[GOLD];
    gold = 100;
    const int personal = (actor.id*100 + 91)*8;
    const int original = Era::tile(type_point(5,5,0))*8;
    const int offered = Era::tile(type_point(7,5,0))*8;
    Era::configureLandmarks();
    Headless::silence();
    {
        Era::AdventureVisit visit(actor,LandmarkOrder::place(5),type_point(5,5,0),true);
        check(visit.enter() && !visit.use() && gold==110 &&
              !Era::read(Era::LandmarkState,original) && !Era::read(Era::PersonalState,personal),
              "a passing landmark listener discards its draft before the next listener runs");
        check(!visit.use() && gold==110, "one activation cannot collect the same automatic offer twice");
    }
    check(LandmarkOrder::use(actor,6) && gold==110 &&
          (gpGame->worldMap.cell(6,5,0)->item_id.visited_bits & 1) &&
          gpGame->worldMap.cell(6,5,0)->pyramid_is_guarded(),
          "a refusal can remember the entrance without closing it or spending gold");
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(LandmarkOrder::use(actor,7) && Headless::answers.empty() && gold==110 &&
          !Era::read(Era::LandmarkState,offered) && !Era::read(Era::PersonalState,personal),
          "declining a claimed offer cannot reach a second award");
    void (*dialog)(TNormalDialogInfo) = DoNormalDialog;
    Headless::replace(dialog,LandmarkOrder::replaceBridge);
    Headless::expectedReport = "landmark_first onVisit: landmark visitor, turn or entrance changed";
    const bool stopped = LandmarkOrder::use(actor,7);
    Headless::replace(dialog,Headless::onDialog);
    check(stopped && Headless::expectedReport.empty() && gold==110 &&
          !Era::read(Era::LandmarkState,offered) && !Era::read(Era::PersonalState,personal),
          "replacing the bridge during a question cancels both its price and memory");
    check(LandmarkOrder::use(actor,7) && gold==95 && Era::read(Era::LandmarkState,offered)==2 &&
          Era::read(Era::PersonalState,personal)==1,
          "a new offer keeps its selected key through confirmation and settles once");
    Headless::expectedReport = "landmark_first onVisit: a claimed visit cannot pass its next step";
    check(LandmarkOrder::use(actor,9) && Headless::expectedReport.empty() && gold==95,
          "an author cannot hand off the answer to another listener");
    Headless::expectedReport = "landmark_first onVisit: empty landmark menu";
    check(LandmarkOrder::use(actor,10) && Headless::expectedReport.empty() &&
          !gpGame->worldMap.cell(10,5,0)->item_id.visited_bits,
          "a malformed menu is rejected before recording a visit");
    Headless::expectedReport = "landmark_first onVisit: too many automatic steps without a choice";
    check(LandmarkOrder::use(actor,8) && Headless::expectedReport.empty() && gold==95,
          "the host stops a repeating automatic step without releasing the offer");
}
