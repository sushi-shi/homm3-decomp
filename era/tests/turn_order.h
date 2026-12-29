#include "era_turn_order.h"
#include "era_changes.h"
#include "era_choice.h"

namespace TurnOrderChecks {
using namespace Era;

// The fixtures use one roster hero, one foreign hero and a garrison.
static hero& subject(int id)
{
    return *gpGame->GetHero(THeroID(id));
}

static void seat(int player)
{
    giCurPlayer = player;
    gpCurPlayer = &gpGame->player[player];
    giCurPlayerBit = 1 << player;
}

static void setup()
{
    seat(0);
    gpGame->month = gpGame->day = 1;
    gpGame->week = 2;
    for (int id = 0; id <= 2; ++id) {
        hero& who = subject(id);
        who.playerOwner = id == 1 ? 5 : 0;
        who.Level = 4;
        who.SSLevel[eSecSkillOffense] = eMasteryExpert;
        who.heroArmy.Initialize();
        who.heroArmy.Add(eCreaturePikeman, 4 * (id + 1), 0);
    }
    playerData& p = gpGame->player[0];
    p.numHeroes = 1;
    p.heroes[0] = THeroID(0);
    gpGame->townPool.resize(1);
    town& home = gpGame->townPool[0];
    home.id = 0;
    home.townType = eTownCastle;
    home.playerOwner = 0;
    home.garrisonHero = THeroID(2);
    home.occupyingHero = eHeroNone;
    p.resources[GOLD] = 1;
    p.resources[WOOD] = 2;
    p.resources[MERCURY] = p.resources[CRYSTAL] = p.resources[ORE] = 0;
    store(Mithril, 0, 2);
}

static bool cell(const char* name, const MemoryActor& actor, int index, int value)
{
    Listener who;
    for (bool more = firstListener(onTurn, who); more; more = nextListener(who))
        if (!strcmp(who.module, name))
            return FixMemory::has(who, actor, index, value);
    return false;
}

static bool paidMemory()
{
    return cell("turn_open", MemoryActor::forPlayer(0), 0, 23) &&
           cell("turn_hire", MemoryActor::forHero(0, 0), 0, 31) &&
           cell("turn_hire", MemoryActor::forHero(2, 0), 0, 39) &&
           cell("turn_review", MemoryActor::forHero(0, 0), 0, 47) &&
           cell("turn_review", MemoryActor::forHero(2, 0), 0, 0);
}

static void order()
{
    i32* resources = gpCurPlayer->resources;
    TurnOrder phase(TurnPhaseReady, 0, true);
    check(phase.before(INT_MAX) && resources[GOLD] == 1, "The upper priority boundary excludes its tie");
    check(phase.before(1500) && phase.before(1500) && resources[GOLD] == 11 &&
          subject(0).heroArmy.numTroops[0] == 4, "The maximum priority grants once before native work");
    resources[GOLD] += 5;
    check(phase.before(INT_MIN) && !resources[WOOD] && !read(Mithril, 0) && resources[GOLD] == 2 &&
          resources[MERCURY] == 3 && !resources[CRYSTAL] && subject(0).heroArmy.numTroops[0] == 8 &&
          subject(1).heroArmy.numTroops[0] == 8 && subject(2).heroArmy.numTroops[0] == 13 && paidMemory(),
          "Number then profile order resolves ties and fresh hero views include the paid stack and garrison");
    check(phase.finish() && resources[CRYSTAL] == 5, "Finish includes the minimum signed priority");
}

static void reload()
{
    TurnOrder switched(TurnPhaseReady, 0, true);
    check(switched.before(1500), "Start a second pass for the active seat");
    seat(5);
    check(!switched.finish(), "Changing seats interrupts a pending turn");
    seat(0);
    check(!switched.finish() && !gpCurPlayer->resources[ORE], "A returning seat cannot resume its old cursor");

    FixMemory::Trailer file;
    std::string choice;
    TurnOrder previous(TurnPhaseReady, 0, true);
    if (!previous.before(1500) || !saveChoice(&file) || !saveState(&file) || !loadChoice(&file, choice) ||
        choice.empty() || !beginScenario(true, choice) || !loadState(&file)) {
        check(false, "Save and restore the active turn scripts and their private trailer");
        return;
    }
    check(!previous.finish() && !gpCurPlayer->resources[ORE] && paidMemory(),
          "Reload restores the same module cells but invalidates the suspended turn");
    TurnOrder next(TurnPhaseReady, 0, true);
    check(next.finish() && gpCurPlayer->resources[ORE] == 1 && gpCurPlayer->resources[GOLD] == 2 &&
          subject(0).heroArmy.numTroops[0] == 8 && subject(2).heroArmy.numTroops[0] == 13,
          "The restored listeners read their own receipts without buying the stack twice");
    TurnOrder oldMap(TurnPhaseReady, 0, true);
    check(oldMap.before(1500), "Suspend a listener before replacing the map");
    clearMapState();
    startMemory();
    check(!oldMap.finish() && cell("turn_hire", MemoryActor::forHero(0, 0), 0, 0),
          "A fresh map invalidates the cursor even with the same profile and player");
}

static bool rejected(TurnOrder& phase, const char* reason)
{
    Headless::expectedReport = std::string("turn_probe onTurn: ") + reason;
    const bool advanced = phase.before(INT_MIN);
    const bool reported = Headless::expectedReport.empty();
    Headless::expectedReport = "";
    return advanced && reported;
}

static bool unchanged(const Wallet& previous)
{
    Wallet current;
    return snapshotWallet(current, previous.player) && !memcmp(&previous, &current, sizeof(current));
}

static void day()
{
    seat(5);
    Wallet yesterday = {0};
    check(snapshotWallet(yesterday, 5), "The previous seat has a live wallet");
    changeModuleSetting("turn_probe", 1);
    TurnOrder bad(TurnPhaseDay, -1, false);
    check(rejected(bad, "the day has no player treasury") && bad.finish() && unchanged(yesterday) &&
          cell("turn_probe", MemoryActor::forMap(), 0, 0),
          "A day payment cannot spend yesterday's wallet or commit a map receipt");
    changeModuleSetting("turn_probe", 2);
    TurnOrder good(TurnPhaseDay, -1, false);
    check(good.finish() && unchanged(yesterday) && cell("turn_probe", MemoryActor::forMap(), 0, 73),
          "A day can write map memory without financial authority");
    seat(0);
}

static void objectWalk()
{
    // One event without a trigger and two wandering Genies. A third
    // Genie has no trigger and must not enter the exposed-only search.
    const type_point at[] = {type_point(11,8,0), type_point(14,8,0), type_point(7,9,0), type_point(5,8,0)};
    NewmapCell saved[4];
    int i;
    for (i=0; i<4; ++i) {
        NewmapCell& c=*gpGame->get_cell(at[i]);
        saved[i]=c;
        c.type=i ? MONSTER : EVENT;
        c.objectIndex=i ? eCreatureGenie : 23;
        c.is_trigger=i==1 || i==2;
    }
    changeModuleSetting("turn_probe",101);
    TurnOrder sites(TurnPhaseDay, -1, true);
    check(sites.finish(),"Grouped selections follow map order and later selections start over");
    changeModuleSetting("turn_probe",102);
    TurnOrder receipt(TurnPhaseDay, -1, true);
    check(receipt.finish() && cell("turn_probe",MemoryActor::forMap(),5,5),
          "An exposed monster walk sees two Genies twice and a placed event once");
    const char* const reasons[] = {"invalid object selection or turn phase",
        "object selectors require an object walk", "an object response can change only its current site"};
    for (i=0; i<3; ++i) {
        changeModuleSetting("turn_probe",103+i);
        TurnOrder bad(TurnPhaseDay,-1,true);
        check(rejected(bad,reasons[i]) && cell("turn_probe",MemoryActor::forMap(),5,5),
              "Overlapping selectors, stray filters and object memory writes leave the map receipt intact");
    }
    gpGame->get_cell(at[1])->monster_info.qty = 10;
    const char* const wrongSite[] = {"object changes require an object walk",
        "a count change requires the current monster stack",
        "a weekly receipt requires the first human's full monster pass",
        "a conversion requires the offered upgrade at this tier",
        "a growth date requires a newly full stack"};
    const int eventInfo = gpGame->get_cell(at[0])->extraInfo;
    const int stackInfo = gpGame->get_cell(at[1])->extraInfo;
    const int week = read(AIGrowthWeek, 0);
    for (i=0; i<5; ++i) {
        changeModuleSetting("turn_probe",75+i);
        TurnOrder bad(TurnPhaseDay,-1,true);
        check(rejected(bad,wrongSite[i]) && gpGame->get_cell(at[0])->extraInfo == eventInfo &&
              gpGame->get_cell(at[1])->extraInfo == stackInfo && read(AIGrowthWeek, 0) == week,
              "Invalid stack edits, upgrades and unrelated weekly receipts leave the map unchanged");
    }
    const int mines = gpGame->minePool.size();
    mine& shaft = guardTarget(at[1]);
    shaft.m_guards.Add(eCreatureAngel,2,0);
    for (i=0; i<4; ++i) {
        shaft.playerOwner = i == 1 ? 0 : NO_PLAYER;
        changeModuleSetting("turn_probe",140+i);
        TurnOrder bad(TurnPhaseDay,-1,true);
        const char* reason = i ? "invalid guards, timer or treasure for this object" :
                                 "guard changes require an object walk";
        check(rejected(bad,reason) && shaft.m_guards.armies[0] == eCreatureAngel &&
              shaft.m_guards.numTroops[0] == 2,
              "Guard orders require an unclaimed site, valid stacks and no unrelated monster changes");
    }
    gpGame->minePool.resize(mines);
    for (i=0; i<4; ++i)
        *gpGame->get_cell(at[i])=saved[i];
    changeModuleSetting("turn_probe",106);
    TurnOrder refresh(TurnPhaseBegin,0,true);
    check(refresh.finish(),"A local hero walk exposes both tiers and can refresh the player's bars");
    seat(5);
    TurnOrder foreign(TurnPhaseBegin,5,false);
    check(rejected(foreign, "a refresh requires a local human's hero walk"),
          "A computer walk cannot refresh the observer's bars");
    seat(0);
    const TurnPhaseNames phases[] = {TurnPhaseDay, TurnPhaseRestore, TurnPhaseBegin};
    const int hp = akCreatureTypeTraits[eCreaturePikeman].hitPoints;
    for (i=0; i<3; ++i) {
        changeModuleSetting("turn_probe",107+i);
        TurnOrder bad(phases[i],i==2 ? 0 : -1,true);
        check(rejected(bad,"a creature bonus requires its own day or restore summary") &&
              hp == akCreatureTypeTraits[eCreaturePikeman].hitPoints &&
              cell("turn_probe",MemoryActor::forMap(),5,5),
              "A mixed or mistimed change leaves creature and saved totals intact");
    }
}

static bool refusedPurchase(int mode, const char* reason)
{
    Wallet before;
    if (!snapshotWallet(before, 0))
        return false;
    changeModuleSetting("turn_probe", mode);
    TurnOrder phase(TurnPhaseReady, 0, false);
    if (!rejected(phase, reason))
        return false;
    const armyGroup& army = subject(0).heroArmy;
    return unchanged(before) && army.numTroops[0] == 8 &&
           army.armies[6] == eCreatureNone && !army.numTroops[6] &&
           cell("turn_probe", MemoryActor::forHero(0, 0), 0, 0) &&
           cell("turn_probe", MemoryActor::forPlayer(0), 0, 0) &&
           phase.finish() && gpCurPlayer->resources[MERCURY] == before.resources[MERCURY] + 1;
}

static void purchases()
{
    gpCurPlayer->resources[WOOD] = 2;
    store(Mithril, 0, 2);
    const char* stock = "turn payment exceeds the available stock or capacity";
    const char* walk = "a walk requires a separate summary request";
    const char* army = "turn change requires an occupied stack and a valid final count";
    check(refusedPurchase(3, army),
          "An empty slot cancels a valid stack increase, payment and memory write");
    check(refusedPurchase(4, stock), "A wood shortage rejects every edit and the next listener still runs");
    check(refusedPurchase(5, stock), "A Mithril shortage rejects even an affordable ordinary debit");
    check(refusedPurchase(6, walk), "A hero response cannot start another walk");
    check(refusedPurchase(7, walk), "A summary cannot combine a walk with a wallet edit");
    check(refusedPurchase(11, "a transfer requires a separate settlement request"),
          "A ready phase cannot transfer a player's stock");
    check(refusedPurchase(13, "an army change requires a hero"), "An army edit cannot target a seat summary");
    check(refusedPurchase(14, army), "A stack must retain at least one unit");
    check(refusedPurchase(15, army), "A signed stack increase cannot overflow");
    const char* grant = "a hero grant requires a current hero and room for every gain";
    hero& actor = subject(0);
    const int xp = actor.experience, moves = actor.currMobility;
    const short mana = actor.mana;
    actor.experience = actor.currMobility = actor.mana = 2;
    check(refusedPurchase(71, grant), "A summary cannot grant movement without an owned hero");
    check(refusedPurchase(72, grant), "A refill over capacity cancels the entire purchase");
    check(refusedPurchase(73, grant), "The grant and payment both fail on experience overflow");
    check(refusedPurchase(74, grant), "An overflowing movement allowance cancels the purchase");
    check(actor.experience == 2 && actor.currMobility == 2 && actor.mana == 2,
          "Rejected purchases leave the hero's experience, movement and mana untouched");
    actor.experience = xp;
    actor.currMobility = moves;
    actor.mana = mana;
    const i32 sulfur = gpCurPlayer->resources[SULFUR];
    changeModuleSetting("turn_probe", 16);
    TurnOrder ignored(TurnPhaseReady, 0, false);
    check(ignored.finish() && gpCurPlayer->resources[SULFUR] == sulfur + 1 &&
          cell("turn_probe", MemoryActor::forHero(0, 0), 0, 0),
          "An unset write flag leaves the cell alone alongside a valid payment");

    // A departed hero and duplicate in a stale roster cannot redirect a write.
    gpCurPlayer->numHeroes = 3;
    gpCurPlayer->heroes[0] = THeroID(1);
    gpCurPlayer->heroes[1] = gpCurPlayer->heroes[2] = THeroID(0);
    changeModuleSetting("turn_probe", 12);
    TurnOrder roster(TurnPhaseReady, 0, false);
    check(roster.finish() && cell("turn_probe", MemoryActor::forHero(0, 0), 1, 99) &&
          cell("turn_probe", MemoryActor::forHero(1, 5), 1, 0) && subject(1).heroArmy.numTroops[0] == 8,
          "A stale roster skips another player's hero and visits the remaining owner once");
    changeModuleSetting("turn_probe", 17);
    TurnOrder accepted(TurnPhaseReady, 0, false);
    check(accepted.finish() && gpCurPlayer->resources[WOOD] == 1 && gpCurPlayer->resources[GOLD] == 1 &&
          read(Mithril, 0) == 1 && subject(0).heroArmy.numTroops[0] == 10 &&
          cell("turn_probe", MemoryActor::forHero(0, 0), 0, -1),
          "The same listener can still pay for two units and a receipt after rejected requests");
}

static void rankings()
{
    seat(5);
    subject(0).playerOwner = 5;
    const int gold = gpCurPlayer->resources[GOLD];
    const char* errors[] = {
        "each ranked hero must occur exactly once",
        "each ranked hero must occur exactly once",
        "unused ranking entries must stay empty",
        "a ranking requires a separate response to the hero list",
    };
    for (int i = 0; i < 4; ++i) {
        changeModuleSetting("turn_probe", 71 + i);
        TurnOrder phase(TurnPhaseBegin, 5, false);
        check(rejected(phase, errors[i]) && phase.finish() && !read(AIRoster, 0) &&
              gpCurPlayer->resources[GOLD] == gold,
              "A duplicate, absent, trailing or paid entry cannot replace the computer's hero order");
    }
    const char* const after[] = {
        "a turn announcement requires a separate local human opening request",
        "a walk requires a separate summary request",
        "a hero grant requires a current hero and room for every gain",
        "a turn step requires a prompt or a gameplay change",
    };
    for (int j = 0; j < 4; ++j) {
        changeModuleSetting("turn_probe", 125 + j);
        TurnOrder phase(TurnPhaseBegin, 5, false);
        check(rejected(phase, after[j]) && gpCurPlayer->resources[GOLD] == gold,
              "Announcements and hero walk completions reject mixed and repeated grants");
    }
    subject(0).playerOwner = 0;
    seat(0);
}

static void recovery()
{
    hero& h = subject(1);
    const armyGroup saved = h.heroArmy;
    const int mana = h.mana;
    armyGroup foe;
    foe.Initialize();
    foe.Add(eCreatureAngel, 1, 0);
    for (int mode = 129; mode <= 132; ++mode) {
        h.heroArmy.Initialize();
        h.heroArmy.Add(eCreaturePikeman, 10, 0);
        h.heroArmy.Add(eCreatureHalberdier, 10, 1);
        h.mana = 25;
        ComputerBattle battle;
        battle.begin(&h, &h.heroArmy, NULL, &foe);
        h.heroArmy.numTroops[0] = 5;
        h.heroArmy.numTroops[1] = 8;
        if (mode == 130) h.heroArmy.armies[1] = eCreatureAngel;
        if (mode == 131) h.heroArmy.armies[1] = eCreatureWerewolf;
        h.mana = 0;
        changeModuleSetting("turn_probe", mode);
        if (mode <= 130)
            Headless::expectedReport = "turn_probe onArmyRecovery: army recovery exceeds the losses in this battle";
        battle.recover(&h, NULL, false);
        if (mode <= 130) {
            check(Headless::expectedReport.empty() && h.heroArmy.numTroops[0] == 5 &&
                  h.heroArmy.numTroops[1] == 8 && h.mana == 0,
                  "Overdrawn losses and replacement creatures cancel all recovery and mana");
            Headless::expectedReport = "";
        } else {
            check(h.heroArmy.numTroops[0] == 6 && h.heroArmy.numTroops[1] == 10 &&
                  h.heroArmy.armies[1] == eCreatureHalberdier && h.mana == 25,
                  "Exact losses can be recovered from surviving troops or their temporary Werewolf form");
        }
    }
    h.heroArmy = saved;
    h.mana = short(mana);
}

static void retraining()
{
    const int setup = gbInNewGameSetup;
    gbInNewGameSetup = 0;
    hero learner;
    learner.initialize(eHeroRislav);
    learner.playerOwner = 5;
    setSkill(&learner, eSecSkillScouting, eMasteryAdvanced);
    setSkill(&learner, eSecSkillOffense, eMasteryNone);
    check(learner.equip_artifact(eArtifactSwordOfHellfire, eArtifactSlotRightHand),
          "A ranked hero can wear an artifact while learning");
    store(AIRoster, 0, 1);
    store(AIRoster, 1, 6);
    store(AIRoster, 3, learner.id);
    for (int mode = 133; mode <= 137; ++mode) {
        LevelPlan plan(&learner, ePriSkillAttack, learner.Level);
        changeModuleSetting("turn_probe", mode);
        if (mode < 137)
            Headless::expectedReport = "turn_probe onHeroLevel: invalid level award or skill offer";
        runLevel(&learner, plan, HeroLevelPhaseLearned);
        check(learner.IsWieldingArtifact(eArtifactSwordOfHellfire),
              "A retraining check always restores the hero's equipment");
        if (mode < 137) {
            check(Headless::expectedReport.empty() && learner.SSLevel[eSecSkillScouting] == eMasteryAdvanced &&
                  !learner.SSLevel[eSecSkillOffense],
                  "A premature, incomplete, upgraded or trailing skill edit cancels the entire replacement");
            Headless::expectedReport = "";
        } else {
            check(!learner.SSLevel[eSecSkillScouting] && learner.SSLevel[eSecSkillOffense] == eMasteryAdvanced,
                  "A ranked computer hero can replace a natural skill at exactly the same mastery");
        }
    }
    store(AIRoster, 0, 0);
    store(AIRoster, 1, 0);
    store(AIRoster, 3, 0);
    gbInNewGameSetup = setup;
}

static void actors()
{
    hero& h = subject(0);
    h.mana = 25;
    const int xp = h.experience;
    const int attack = h.GetStoredPrimarySkill(0);
    const int population = gpGame->townPool[0].population[0];
    const char* errors[] = {
        "actor passes require an actor walk",
        "unused actor passes must stay empty",
        "invalid or repeated daily difficulty request",
        "an actor walk requires its own opening listener and handler",
    };
    for (int mode = 150; mode <= 159; ++mode) {
        changeModuleSetting("turn_probe", mode);
        TurnOrder phase(TurnPhaseBegin, 0, false);
        if (mode <= 153) {
            check(rejected(phase, errors[mode-150]) && phase.finish(),
                  "An opening rejects hidden, trailing, unauthorized or repeated actor walks");
        } else if (mode < 159) {
            Headless::expectedReport = "turn_probe onTurnActor: invalid actor grant or equipment request";
            check(phase.finish() && Headless::expectedReport.empty(),
                  "Hero and town grants reject mixed actions, impossible spell swaps and excess amounts");
            Headless::expectedReport = "";
        } else {
            check(phase.finish() && h.heroArmy.numTroops[0] == 12 && h.mana == 30 &&
                  cell("turn_probe", MemoryActor::forPlayer(0), 7, 159),
                  "The owning script can inspect a grant and resume with the active seat's summary");
            continue;
        }
        check(h.mana == 25 && h.experience == xp && h.heroArmy.numTroops[0] == 10 &&
              h.GetStoredPrimarySkill(0) == attack && gpGame->townPool[0].population[0] == population,
              "Rejected plans leave troops, experience, mana, skill points and recruits alone");
    }
}

static void tavern()
{
    advManager* window = gpAdvManager;
    gpAdvManager = NULL;
    town& home = gpGame->townPool[0];
    home.mapX = home.mapY = 12;
    home.mapZ = 0;
    home.playerOwner = 5;
    home.set_mask(bitNumber[TAVERN_ID]);
    NewmapCell* gate = gpGame->get_cell(home.get_location());
    const NewmapCell previous = *gate;
    gate->type = TOWN;
    gate->is_trigger = true;
    gate->extraInfo = home.id;
    playerData& p = gpGame->player[5];
    hero& offer = subject(eHeroMephala);
    offer.playerOwner = NO_PLAYER;
    offer.add_to_backpack(eArtifactCloverOfFortune);
    p.numHeroes = 0;
    p.recruits[0] = offer.id;
    p.recruits[1] = eHeroNone;
    gpGame->heroAllocInfo[offer.id] = hero::HERO_AVAILABILITY_RESERVED;
    changeModuleSetting("turn_probe", 180);
    TurnOrder human(TurnPhaseBegin, 0, false);
    check(rejected(human, "a tavern walk requires a computer's opening turn and its own handler"),
          "A free computer draft cannot target the local human");
    seat(5);
    for (int mode = 181; mode <= 186; ++mode) {
        home.occupyingHero = mode == 181 ? eHeroGier : eHeroNone;
        changeModuleSetting("turn_probe", mode);
        Headless::expectedReport = mode == 186 ?
            "turn_probe onTavernOrder: the selected tavern hire or dismissal is no longer available" :
            "turn_probe onTavernOrder: invalid tavern choice or roster position";
        TurnOrder phase(TurnPhaseBegin, 5, false);
        check(phase.finish() && Headless::expectedReport.empty() && !p.numHeroes &&
              p.recruits[0] == offer.id && offer.playerOwner == NO_PLAYER &&
              artifactCopies(&offer,eArtifactCloverOfFortune,false) == 1 && gate->type == TOWN,
              "A bad gate, absent offer, invalid roster or closed map leaves both offer and gear untouched");
        Headless::expectedReport = "";
    }
    *gate = previous;
    p.recruits[0] = eHeroNone;
    home.playerOwner = 0;
    gpAdvManager = window;
    seat(0);
}

static bool refusedTransfer(int mode, const char* reason)
{
    Wallet giver, receiver;
    if (!snapshotWallet(giver, 5) || !snapshotWallet(receiver, 1))
        return false;
    changeModuleSetting("turn_probe", mode);
    TurnOrder phase(TurnPhaseSettle, 5, false);
    return rejected(phase, reason) && phase.finish() && unchanged(giver) && unchanged(receiver);
}

static void transfers()
{
    playerData& giver = gpGame->player[5];
    playerData& receiver = gpGame->player[1];
    gpGame->playerDead[1] = false;
    giver.isHuman = receiver.isHuman = false;
    gpGame->sMapHeader.teamInfo[5] = 2;
    gpGame->sMapHeader.teamInfo[1] = 1;
    giver.resources[WOOD] = 2;
    giver.resources[GOLD] = 8;
    receiver.resources[WOOD] = receiver.resources[GOLD] = 1;
    store(Mithril, 5, 3);
    store(Mithril, 1, 1);
    const char* team = "a transfer requires two surviving computer allies";
    const char* single = "a transfer requires a separate settlement request";
    const char* limits = "transfer exceeds the available stock or recipient capacity";
    check(refusedTransfer(8, team), "An enemy cannot collect an AI settlement");
    gpGame->sMapHeader.teamInfo[1] = 2;
    receiver.isHuman = true;
    check(refusedTransfer(8, team), "A human ally cannot collect an AI settlement");
    receiver.isHuman = false;
    giver.isHuman = true;
    check(refusedTransfer(8, team), "An AI cannot receive a human player's income");
    giver.isHuman = false;
    check(refusedTransfer(9, single), "Settlement cannot transfer back to the same seat");
    check(refusedTransfer(10, single), "A transfer and a purchase cannot share a request");
    receiver.resources[GOLD] = INT_MAX - 4;
    check(refusedTransfer(8, limits), "Recipient gold overflow preserves both wallets and all bars");
    receiver.resources[GOLD] = 1;
    store(Mithril, 1, INT_MAX - 2);
    check(refusedTransfer(8, limits), "Recipient Mithril overflow also preserves the donor's wood and gold");
    store(Mithril, 1, 1);
    store(Mithril, 5, 2);
    check(refusedTransfer(8, limits), "A transfer cannot assign its sender a new debt");
    store(Mithril, 5, 3);
    TurnOrder exact(TurnPhaseSettle, 5, false);
    check(exact.finish() && !giver.resources[WOOD] && giver.resources[GOLD] == 3 && !read(Mithril, 5) &&
          receiver.resources[WOOD] == 3 && receiver.resources[GOLD] == 6 && read(Mithril, 1) == 4,
          "Settlement moves exactly the requested stock between surviving computer allies");
}
} // namespace TurnOrderChecks

#include "turn_prompt.h"

static void checkTurnOrder()
{
    TurnOrderChecks::setup();
    TurnOrderChecks::order();
    TurnOrderChecks::reload();
    TurnOrderChecks::day();
    TurnOrderChecks::objectWalk();
    TurnOrderChecks::purchases();
    TurnOrderChecks::rankings();
    TurnOrderChecks::recovery();
    TurnOrderChecks::retraining();
    TurnOrderChecks::actors();
    TurnOrderChecks::tavern();
    TurnOrderChecks::transfers();
    TurnOrderChecks::prompts();
}
