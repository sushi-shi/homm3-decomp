namespace TurnOrderChecks {
using namespace Era;

static bool refusedPrompt(int mode, const char* reason)
{
    Wallet before;
    if (!snapshotWallet(before, 0))
        return false;
    Headless::silence();
    changeModuleSetting("turn_probe", mode);
    TurnOrder phase(TurnPhaseReady, 0, false);
    return rejected(phase, reason) && unchanged(before) &&
           cell("turn_probe", MemoryActor::forPlayer(0), 13, 0) &&
           phase.finish() && gpCurPlayer->resources[MERCURY] == before.resources[MERCURY] + 1;
}

// A modal handler can transfer a hero or change the seat. The original
// listener must receive no reply after either transition.
static bool changeSeat;
static int changeOffer;
static int visits;
static int interruptPrompt(const Prompt& prompt)
{
    ++visits;
    if (changeOffer) {
        if (changeOffer == 165) {
            subject(0).clearBackpackSlot(63);
            subject(0).add_to_backpack(type_artifact(eArtifactBirdOfPerception), 63);
        } else {
            ++subject(0).heroArmy.numTroops[0];
        }
        return 1;
    }
    check(prompt.kind == PromptQuestion && prompt.count == 1 &&
          prompt.pictures[0].kind == RES_MONSTER && prompt.pictures[0].number == eCreaturePikeman,
          "The prompt owns the picture and the question returned by the listener");
    if (changeSeat)
        seat(5);
    else
        subject(0).playerOwner = 5;
    return 1;
}

static int joins;
static void refuseGroup(hero* who, armyGroup& guests, bool guards)
{
    ++joins;
    check(who == &subject(0) && guards && guests.armies[0] == eCreatureLightCrossbowman && guests.numTroops[0] == 3 &&
          guests.armies[1] == eCreaturePikeman && guests.numTroops[1] == 2 && guests.GetNumArmies() == 2,
          "The native Leave Guards dialog receives the complete offer in order");
}

static void joinOffers()
{
    setup();
    joins = 0;
    void (*choose)(hero*, armyGroup&, bool) = do_monster_join_dialog;
    Headless::replace(choose, refuseGroup);
    const char* reason = "a join requires a separate valid offer to the current hero";
    armyGroup& army = subject(0).heroArmy;
    for (int mode = 122; mode <= 124; ++mode) {
        changeModuleSetting("turn_probe", mode);
        const int count = mode == 123 ? INT_MAX : 4;
        army.numTroops[0] = count;
        TurnOrder bad(TurnPhaseReady, 0, false);
        check(rejected(bad, reason) && bad.finish() && !joins && gpCurPlayer->resources[WOOD] == 2 &&
              army.GetNumArmies() == 1 && army.numTroops[0] == count,
              "Mixed, overflowing or sparse group offers give no partial stack");
    }
    const MemoryActor actor = MemoryActor::forHero(0, 0);
    changeModuleSetting("turn_probe", 120);
    TurnOrder cancel(TurnPhaseReady, 0, false);
    check(cancel.finish() && joins == 1 && army.GetNumArmies() == 1 && cell("turn_probe", actor, 12, 0),
          "Taking no troops produces no successful receipt");
    changeModuleSetting("turn_probe", 121);
    gbGoSolo = true;
    TurnOrder automatic(TurnPhaseReady, 0, false);
    check(automatic.finish() && joins == 1 && army.numTroops[0] == 6 && army.numTroops[1] == 3 &&
          cell("turn_probe", actor, 12, 3),
          "Go Solo joins both stacks without a window and reports the fresh army");
    gbGoSolo = false;
}

static void prizeOffers()
{
    setup();
    hero& h = subject(0);
    const hero old = h;
    h.currMobility = 100;
    h.clearBackpackSlot(62);
    h.clearBackpackSlot(63);
    check(h.add_to_backpack(type_artifact(eArtifactDeadMansBoots), 62) &&
          h.add_to_backpack(type_artifact(eArtifactDeadMansBoots), 63),
          "Two equal artifacts occupy distinct positions at the end of the pack");
    for (int mode = 161; mode <= 169; ++mode) {
        if (mode == 166)
            continue;
        changeModuleSetting("turn_probe", mode);
        changeOffer = mode == 165 || mode == 169 ? mode : 0;
        const char* reason = changeOffer ? "a turn prompt lost its equipment or troops" :
            mode == 161 ? "a prize requires a separate inspected-hero response" :
            mode == 163 ? "the equipment price requires an available slot" : "invalid prize, stack or inventory";
        TurnOrder bad(TurnPhaseReady, 0, false);
        check(rejected(bad, reason) && bad.finish() && gpCurPlayer->resources[WOOD] == 2 &&
              h.get_backpack(62).type == eArtifactDeadMansBoots &&
              h.get_backpack(63).type == (mode == 165 ? eArtifactBirdOfPerception : eArtifactDeadMansBoots) &&
              h.currMobility == 100 && h.heroArmy.numTroops[0] == (mode == 169 ? 5 : 4),
              "Stale and invalid equipment trades leave both the price and reward alone");
        if (mode == 165) {
            h.clearBackpackSlot(63);
            h.add_to_backpack(type_artifact(eArtifactDeadMansBoots), 63);
        }
    }
    changeOffer = 0;
    changeModuleSetting("turn_probe", 160);
    TurnOrder buy(TurnPhaseReady, 0, false);
    check(buy.finish() && h.currMobility == 125 && h.get_backpack(62).type == eArtifactDeadMansBoots &&
          h.get_backpack(63).type == eArtifactNone && cell("turn_probe", MemoryActor::forHero(0, 0), 6, 125),
          "An item buys movement once and the receipt sees only the selected copy removed");
    changeModuleSetting("turn_probe", 166);
    h.add_to_backpack(type_artifact(eArtifactDeadMansBoots), 63);
    TurnOrder grow(TurnPhaseReady, 0, false);
    check(grow.finish() && h.heroArmy.numTroops[0] == 8 && h.get_backpack(63).type == eArtifactNone,
          "The same exchange can buy fresh soldiers for an occupied stack");
    h = old;
}

static void prompts()
{
    setup();
    const int local = giThisGamePos;
    const bool solo = gbGoSolo;
    giThisGamePos = 0;
    gbGoSolo = false;
    const char* separate = "a turn prompt requires a separate request and a step for an answer";
    const char* active = "a turn prompt requires an active local human";
    check(refusedPrompt(111, separate) && Headless::said.empty(),
          "A price and a memory edit cannot accompany a prompt");
    check(refusedPrompt(112, "a turn step requires a prompt or a gameplay change"),
          "A memory edit alone cannot request another turn step");
    check(refusedPrompt(113, "invalid turn prompt") && Headless::said.empty(),
          "An out-of-range artifact never reaches the picture renderer");
    check(refusedPrompt(116, separate) && Headless::said.empty(),
          "The listener must request a walk separately from a question");
    check(refusedPrompt(117, "invalid turn prompt"),
          "Inactive prompt fields remain empty even alongside a valid payment");
    check(refusedPrompt(118, separate), "A grant and a prompt cannot share a request");
    check(refusedPrompt(114, "too many turn prompts for one subject") && Headless::said.size() == 16,
          "A repeating question stops at the prompt limit and permits later listeners");
    gpCurPlayer->isLocal = false;
    check(refusedPrompt(115, active) && Headless::said.empty(), "A remote player cannot open a local notice");
    gpCurPlayer->isLocal = true;
    gpCurPlayer->isHuman = false;
    check(refusedPrompt(115, active) && Headless::said.empty(), "The computer receives no player prompts");
    gpCurPlayer->isHuman = true;
    gbGoSolo = true;
    check(refusedPrompt(115, active) && Headless::said.empty(), "Go Solo cannot open an interactive prompt");
    gbGoSolo = false;
    Headless::silence();
    TurnOrder localNotice(TurnPhaseReady, 0, false);
    check(localNotice.finish() && Headless::said.size() == 1 && Headless::heard("Summary notice"),
          "A local terminal notice needs no repeat call");

    changeModuleSetting("turn_probe", 119);
    const char* lines[] = {"0", "1", "1", "2", "1x", "", "429496729600"};
    const int answers[] = {100, 1, -1, -1, -1, -1, -1};
    for (int i = 0; i < 7; ++i) {
        Headless::silence();
        Headless::lines.push_back(Headless::TypedLine(lines[i], i != 2));
        TurnOrder amount(TurnPhaseReady, 0, false);
        check(amount.finish() && Headless::lines.empty() &&
              cell("turn_probe", MemoryActor::forPlayer(0), 14, answers[i]),
              "Amount zero and the upper bound are distinct from Cancel, malformed and overflowing input");
    }

    changeModuleSetting("turn_probe", 110);
    Headless::silence();
    Headless::answers.push_back(DIALOG_RETURN_DECLINE);
    TurnOrder no(TurnPhaseReady, 0, false);
    check(no.finish() && Headless::said.size() == 1 && !Headless::heard("How many?") &&
          gpCurPlayer->resources[WOOD] == 2 && subject(0).heroArmy.numTroops[0] == 4,
          "Declining the hire asks for no amount and makes no edit");
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("2", false));
    TurnOrder cancel(TurnPhaseReady, 0, false);
    check(cancel.finish() && Headless::lines.empty() && gpCurPlayer->resources[WOOD] == 2 &&
          cell("turn_probe", MemoryActor::forHero(0, 0), 13, 0) && !Headless::heard("recruits joined"),
          "Cancel after entering a valid amount spends nothing and leaves no receipt");
    Headless::silence();
    Headless::lines.push_back(Headless::TypedLine("2"));
    TurnOrder yes(TurnPhaseReady, 0, false);
    check(yes.finish() && Headless::lines.empty() && !gpCurPlayer->resources[WOOD] &&
          subject(0).heroArmy.numTroops[0] == 6 && cell("turn_probe", MemoryActor::forHero(0, 0), 13, 2) &&
          Headless::heard("Two recruits joined."),
          "The final notice sees the fresh treasury, stack and private memory of the paid hero");

    Headless::replace(Era::showPrompt, interruptPrompt);
    Headless::silence();
    visits = 0;
    changeSeat = false;
    gpCurPlayer->resources[WOOD] = 2;
    TurnOrder stolen(TurnPhaseReady, 0, false);
    check(rejected(stolen, "a turn prompt lost its subject") && stolen.finish() && visits == 1 &&
          !Headless::heard("How many?") && gpCurPlayer->resources[WOOD] == 2,
          "A transferred hero cannot answer the original player's question");
    subject(0).playerOwner = 0;
    changeSeat = true;
    TurnOrder handoff(TurnPhaseReady, 0, false);
    check(!handoff.finish() && visits == 2 && !Headless::heard("How many?"),
          "A hot seat change abandons the pending question");
    seat(0);
    check(!handoff.finish() && gpCurPlayer->resources[WOOD] == 2 &&
          subject(0).heroArmy.numTroops[0] == 6,
          "Returning to the original seat cannot resume its abandoned purchase");
    prizeOffers();
    joinOffers();
    const int oldForecast = read(CurrentMagicWeek, 0);
    store(CurrentMagicWeek, 0, 7);
    for (int mode = 144; mode <= 146; ++mode) {
        changeModuleSetting("turn_probe", mode);
        TurnOrder bad(TurnPhaseBegin, 0, mode != 144);
        check(rejected(bad, "a forecast requires a separate first-seat opening request") && bad.finish() &&
              read(CurrentMagicWeek, 0) == 7 && gpCurPlayer->resources[WOOD] == 2,
              "Later seats, unmarked writes and mixed payments cannot replace the shared forecast");
    }
    store(CurrentMagicWeek, 0, oldForecast);
    giThisGamePos = local;
    gbGoSolo = solo;
}
} // namespace TurnOrderChecks
