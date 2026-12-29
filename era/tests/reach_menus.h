// Hero and adventure-map menu actions. Included by integration.cpp.
extern const char* cRandomSignText[];
namespace ReachMenus {

static void sign()
{
    const type_point place(8, 8, 0);
    NewmapCell* tile = gpGame->get_cell(place);
    tile->type = SIGN;
    tile->extraInfo = 0;
    gpGame->signPool.resize(1);
    const char* previous = cRandomSignText[8];
    cRandomSignText[8] = "Take the eastern road";
    Headless::silence();
    check(!Era::readSign(tile, place, 0), "an unseen sign has no right-click text");

    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::lines.push_back(Headless::TypedLine("Ignore the eastern road", false));
    Era::editSign(tile, place, 0, true);
    check(Headless::answers.empty() && Headless::lines.empty() &&
          Headless::heard("Enter new message for Sign Post") && !gpGame->signPool[0].hasText &&
          Era::readSign(tile,place,0) && Headless::heard("Take the eastern road"),
          "Cancel leaves an unedited sign on its normal localized line");
    {
        TGzFile save("sign-pool.gz", "wb6");
        check(Era::saveState(&save),"save the unedited sign's visitor mask");
    }
    Era::store(Era::ReadSign,Era::tile(place),0);
    {
        TGzFile save("sign-pool.gz", "rb");
        check(Era::loadState(&save),"reload the sign visitor mask");
    }
    DeleteFileA("sign-pool.gz");
    Headless::silence();
    check(Era::readSign(tile,place,0) && Headless::heard("Take the eastern road"),
          "the sign uses its same fallback row after reloading");
    cRandomSignText[8] = previous;
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::lines.push_back(Headless::TypedLine("Beware of dragons"));
    Era::editSign(tile, place, 0, true);
    const Sign& post = gpGame->signPool[0];
    check(post.hasText && post.signText == "Beware of dragons", "a confirmed edit replaces the fallback line");
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::lines.push_back(Headless::TypedLine("Changed", false));
    Era::editSign(tile, place, 0, true);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    Headless::lines.push_back(Headless::TypedLine(""));
    Era::editSign(tile, place, 0, true);
    check(post.signText == "Beware of dragons", "Cancel and an empty response leave existing text alone");
    Headless::silence();
    check(!Era::readSign(tile, place, 5) && Headless::said.empty() &&
          Era::readSign(tile, place, 0) && Headless::heard("Beware of dragons"),
          "only a player who visited the sign can reread the new text");

    gpGame->player[5].isLocal = gpGame->player[5].isHuman = true;
    giCurPlayer = 5;
    gpCurPlayer = &gpGame->player[5];
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    Era::editSign(tile, place, 5, true);
    Headless::silence();
    check(Era::readSign(tile, place, 5) && Headless::heard("Beware of dragons"),
          "declining to rewrite a sign still records the visit");
}

static bool enterTavern(hero& visitor)
{
    const type_point point(5, 4, 0);
    NewmapCell* cell = gpGame->get_cell(point);
    cell->type = TAVERN;
    Era::AdventureVisit visit(visitor, *cell, point, true);
    return visit.landmark();
}

static void tavern(hero& visitor)
{
    // At 300 movement the game of cards and the visit are separate questions.
    const int gold = gpGame->player[0].resources[GOLD];
    visitor.currMobility = 299;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    check(!enterTavern(visitor) && Headless::answers.empty() &&
          Headless::heard("all the card players have gone home") &&
          !Headless::heard("put down a stake") && Headless::heard("look around the tavern"),
          "a tired hero can turn down an ordinary tavern visit without betting");

    visitor.currMobility = 300;
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(enterTavern(visitor) && Headless::answers.empty() &&
          Headless::heard("put down a stake") && Headless::heard("look around the tavern") &&
          visitor.currMobility == 300 && gpGame->player[0].resources[GOLD] == gold,
          "exactly 300 movement permits the card offer and declining it leaves the tavern open");
}

// The card players may ask for the winnings back after a lucky draw.
static void returnWinnings(hero& visitor)
{
    const hero old = visitor;
    visitor.initialize(eHeroGem);
    visitor.playerOwner = 0;
    visitor.setPlace(eArtifactSlotNeck,type_artifact(eArtifactPendantOfCourage));
    i32& gold = gpGame->player[0].resources[GOLD];
    const i32 purse = gold;
    gold = 100;
    Era::Visit e = {0};
    e.site = Era::eTavernSite;
    e.hero = visitor.id;
    e.player = visitor.playerOwner;
    e.x = 5;
    e.y = 4;
    e.human = true;
    e.day = e.week = 1;
    e.phase = 21;
    e.memo[0] = 2;
    e.memo[1] = eCreaturePikeman;
    e.memo[2] = 400;
    e.memo[3] = eArtifactPendantOfCourage;
    Era::VisitPrize prize = {-1};
    Era::VisitResult win = {0};
    check(Era::visitStep(&visitor,e,win) && win.phase==22,
          "the tavern players challenge a lucky win");
    win.artifact = e.memo[3];
    win.payment.change[GOLD] = e.memo[2];
    check(Era::applyVisit(&visitor,e,win,&prize) && gold==500 && !prize.worn && prize.slot==0 &&
          visitor.get_backpack(0).type==eArtifactPendantOfCourage,
          "a duplicate pendant goes to the pack and its exact destination is remembered");
    e.phase = 22;
    e.choice = 0;
    Era::VisitResult settle = {0};
    check(Era::visitStep(&visitor,e,settle) && settle.returnPrize && settle.payment.change[GOLD]==-400,
          "a peaceful settlement returns the wager and its prize together");
    visitor.clearBackpackSlot(0);
    check(!Era::applyVisit(&visitor,e,settle,&prize) && gold==500 &&
          visitor.get_artifact(eArtifactSlotNeck).type==eArtifactPendantOfCourage,
          "an absent prize cannot take the old pendant or any gold");
    visitor.add_to_backpack(type_artifact(eArtifactPendantOfCourage),-1);
    check(Era::applyVisit(&visitor,e,settle,&prize) && gold==100 && prize.id<0 &&
          visitor.get_artifact(eArtifactSlotNeck).type==eArtifactPendantOfCourage &&
          visitor.get_backpack(0).type==eArtifactNone,
          "only the won copy is returned");
    gold = purse;
    visitor = old;
}

static void cheats(hero& visitor)
{
    static advManager view;
    advManager* const saved = gpAdvManager;
    gpAdvManager = &view;
    message press;
    memset(&press, 0, sizeof(press));
    press.id = MESSAGE_WIDGET;
    press.codeX = widget::WIDGET_SELECT;
    press.codeY = 70;  // troop slot 2
    Headless::silence();
    check(!Era::screenInput(Era::HeroScreen, press, &visitor) && Headless::said.empty(),
          "a normal click passes through to the troop");
    press.qualifier = MESSAGE_MODIFIER_ALT;
    Headless::answers.push_back(12); // leave the slot menu
    check(Era::screenInput(Era::HeroScreen, press, &visitor) && Headless::answers.empty() &&
          Headless::heard("Troop Slot 2") && Era::read(Era::CheatChoice, 1) == 12 &&
          visitor.heroArmy.armies[2] == eCreaturePikeman && visitor.heroArmy.numTroops[2] == 3,
          "Alt-click opens the chosen slot and remembers Exit without changing the stack");

    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_ACCEPT);
    check(Era::edit(NULL, NULL, Era::EditToggle, 0) && Headless::answers.empty() &&
          Headless::heard("Disable WoG Cheat Menu?") && Era::read(Era::CheatMode, 0) == -1,
          "confirming the toggle disables the active cheat menu");
    Headless::silence();
    check(!Era::screenInput(Era::HeroScreen, press, &visitor) && Headless::said.empty(),
          "the same Alt-click no longer opens the slot menu");
    gpAdvManager = saved;
}

static void adventure()
{
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    hero& visitor = *gpGame->GetHero(eHeroGem);
    visitor.id = eHeroGem;
    visitor.playerOwner = 0;
    visitor.mapX = visitor.mapY = 4;
    visitor.mapZ = 0;
    visitor.heroArmy.Initialize();
    visitor.heroArmy.armies[2] = eCreaturePikeman;
    visitor.heroArmy.numTroops[2] = 3;
    sign();
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    tavern(visitor);
    returnWinnings(visitor);
    cheats(visitor);
}

static void messages()
{
    giCurPlayer = 0;
    gpCurPlayer = &gpGame->player[0];
    Era::startMessages();
    Headless::silence();
    check(!Era::messageSettings(5) && Headless::said.empty(), "computer players have no message menu");
    // These scripts are disabled in this profile. The window only
    // controls Sorcery and Cards for the current player.
    Era::store(Era::MessageMask,Era::CombatNotice,1);
    Era::store(Era::MessageMask,Era::LoanNotice,33);
    Headless::answers.push_back(1); // mute the first row, Sorcery
    check(Era::messageSettings(0) && Headless::answers.empty() && Headless::heard("Message Disabling") &&
          !Era::showMessage(0, Era::SorceryNotice) && Era::showMessage(0, Era::CardsNotice) &&
          Era::showMessage(5, Era::SorceryNotice),
          "the human can mute Sorcery independently of Cards and of another player");
    Era::startMessages();
    check(!Era::showMessage(0, Era::SorceryNotice) &&
          Era::read(Era::MessageMask,Era::CombatNotice)==1 && Era::read(Era::MessageMask,Era::LoanNotice)==33,
          "the profile restores the selected message choice and both hidden preferences");
    Headless::answers.push_back(0);
    check(Era::messageSettings(0) && Era::showMessage(0,Era::SorceryNotice) &&
          !Era::showMessage(0,Era::CombatNotice), "unchecking every visible row leaves hidden choices untouched");
    const std::string file = std::string(Era::profileDirectory()) + "\\era-messages.txt";
    check(DeleteFileA(file.c_str()) != 0, "remove the temporary message choices");
}

}
