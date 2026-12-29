// Black-box tests through the same ABI as the VC6 game.
#include "../bridge.h"
#include "../rule_api.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using namespace Era::Rules;
extern "C" int __cdecl EraOpenRulesV2(unsigned, unsigned, const char*, const char*, unsigned, Api*, Era::Error*);
static Era::Error error{};
static int checks;

static void check(bool met, const char* message)
{
    if (!met) {
        std::fprintf(stderr, "FAILED %s\n%s\n", message, error.text);
        std::exit(1);
    }
    ++checks;
}

struct Game : Api {
    Game(const char* pack, const std::string& names)
    {
        check(EraOpenRulesV2(Era::schemaId, sizeof(Api), pack, names.c_str(), unsigned(names.size()), this, &error),
              "open profile");
        start(session, 7109);
    }
    ~Game() { close(session); }
    Game(const Game&) = delete;
    Call call(const char* name, Source source, unsigned owner = 0)
    {
        for (unsigned i = 0; i < triggerCount; ++i)
            if (triggers[i].source == source && !std::strcmp(triggers[i].name, name)) {
                Call c{};
                c.trigger = int(i);
                c.owner = owner;
                c.view.day.day = c.view.day.quantity = 1;
                return c;
            }
        check(false, name);
        return {};
    }
    std::string saved()
    {
        const int n = save(session, nullptr, 0, &error);
        check(n > 0, "valid save length");
        std::string bytes(n, 0);
        check(save(session, bytes.data(), n, &error) == n, "save exactly the promised bytes");
        return bytes;
    }
    bool restore(const std::string& bytes)
    {
        return load(session, bytes.data(), unsigned(bytes.size()), &error);
    }
};

struct Offer : Quote {
    Game& game;
    std::vector<Call> inputs;
    Batch batch;
    Offer(Game& game, std::vector<Call> calls, bool expected = true)
        : Quote{}, game(game), inputs(std::move(calls)), batch{inputs.data(), unsigned(inputs.size()), 0, 1000000000}
    {
        check(bool(game.prepare(game.session, &batch, this, &error)) == expected, "quote status");
        if (!expected)
            check(!count && !token && !branches, "refusal leaves no candidate");
    }
    ~Offer() { game.discard(this); }
    Offer(const Offer&) = delete;
    int commit() { return game.accept(game.session, &batch, this, &error); }
    const Effect& only(unsigned i = 0) const
    {
        check(i < count && branches[i].count == 1, "one effect");
        return branches[i].effects[0];
    }
};

#include "rule_admission.h"

static void messages(const char* pack)
{
    Game g(pack, "treasury_spoils\ndeed_chests\ncommander_class\n");
    const auto apply = [&](int event, const auto& input, auto& out) {
        return g.game->combine(g.session, event, &input, sizeof input, &out, sizeof out, &error);
    };

    Era::TownClaim town{};
    town.hall = town.halls[0] = town.incoming.player = town.human = town.visible = 1;
    town.former.resources[6] = 100;
    std::strcpy(town.name, "Fair {town}");
    Era::TownClaimResult seized{};
    check(apply(Era::onTownClaim, town, seized) && seized.transfer.amount[6] == 100 &&
          std::strstr(seized.message, town.name), "town names are literal values, never parsed as templates");

    Era::AdventureUse chest{};
    chest.offer.visit.object = 101;
    chest.offer.visit.subtype = 5;
    chest.cache.rolls[0] = 3; // scroll
    chest.cache.rolls[2] = 12;
    chest.cache.rolls[8] = 475;
    chest.cache.available = 1;
    std::strcpy(chest.cache.spellNames[0], "Frost Ring");
    Era::AdventureUseResult offer{};
    check(apply(Era::onAdventureUse, chest, offer) && offer.options[0].change.prize == Era::CacheScroll &&
          offer.options[1].change.mana == 30 && std::strstr(offer.text, "475") &&
          std::strstr(offer.text, "Frost Ring") && std::strstr(offer.text, "30"),
          "the scroll choice shows the actual gold, spell and mana");
    chest.cache.available = 0;
    offer = {};
    check(apply(Era::onAdventureUse, chest, offer) && offer.options[0].change.mana == 30 &&
          !std::strstr(offer.text, "Frost Ring") && std::strstr(offer.text, "30"),
          "a full backpack removes the scroll choice");

    Era::CommanderRulesResult roles{};
    check(apply(Era::onCommanderRules, Era::CommanderRules{}, roles) && roles.choose &&
          *roles.title && *roles.automatic && *roles.cancel, "commander class actions have captions");
}

static void accounts(const char* pack)
{
    Game g(pack, "project_credit\nscouts\n");
    Call project = g.call("project_credit.credit", Project, 2);
    project.view.day.funds[6] = 900;
    project.view.day.price[6] = 2000;
    project.view.day.price[0] = 4;
    const auto fresh = g.saved();
    Offer buy(g, {project}), competing(g, {project});
    check(buy.count == 1 && buy.branches[0].count == 2, "finance only the two shortfalls");
    check(buy.branches[0].effects[0].amount == 4 && buy.branches[0].effects[1].amount == 1100, "wood and gold");
    const std::string statement = buy.branches[0].receipt;
    check(statement.find("gold  per day 138, outstanding 1375") != std::string::npos &&
          statement.find("wood  per day 1, outstanding 5") != std::string::npos,
          "show the actual signed totals and daily charges");
    check(fresh == g.saved(), "preview does not take a loan");
    ++buy.inputs[0].view.day.price[0];
    check(buy.commit() == Stale && fresh == g.saved(), "changed price rejects the entire agreement");
    --buy.inputs[0].view.day.price[0];
    check(buy.commit() == 0 && buy.commit() == AlreadyAccepted, "one receipt");
    check(competing.commit() == Stale, "a prior quote cannot replace the account");
    std::string borrowed = g.saved();
    char current[513];
    check(g.describe(g.session, project.trigger, project.owner, current, sizeof current) && current == statement,
          "principal can reread the same statement");
    check(!g.describe(g.session, project.trigger, 0, current, sizeof current) && !*current,
          "another player never sees this principal's statement");
    check(borrowed != fresh, "saved account differs");
    Call due = g.call("project_credit.credit", Income, 2);
    due.view.day.day = 2;
    due.view.day.funds[6] = 2000;
    due.view.day.funds[0] = 20;
    Offer pay(g, {due});
    check(pay.branches[0].count == 2 && pay.branches[0].effects[0].amount == -1 &&
          pay.branches[0].effects[1].amount == -138, "rounded installments");
    due.owner = 3;
    Offer third(g, {due});
    check(!third.branches[0].count, "unrelated kingdom has no bill");
    check(g.restore(borrowed) && pay.commit() == Stale, "load invalidates all pending quotes");
    for (size_t n = 0; n < borrowed.size(); ++n)
        check(!g.restore(borrowed.substr(0, n)), "reject every truncated account");
    check(g.saved() == borrowed, "failed loads publish nothing");
    Game other(pack, "scouts\nproject_credit\n");
    check(other.restore(borrowed), "same selection in reverse order");
    Game wrong(pack, "scouts\n");
    check(!wrong.restore(borrowed), "different effective profile cannot load the account");

    Call toggle = g.call("scouts.payday.scouts", Training, 12);
    Offer off(g, {toggle});
    check(off.commit() == 0, "save false");
    auto disabled = g.saved();
    check(g.restore(disabled), "restore false");
    Call dawn = g.call("scouts.payday.scouts", Service, 12);
    dawn.view.hero = 1;
    dawn.view.day.day = 8;
    dawn.view.party.skills[3] = 2;
    check(Offer(g, {dawn}).branches[0].count == 0, "false survives reload");
    dawn.owner = 13;
    check(Offer(g, {dawn}).only().amount == 3, "different hero receives its default");
    g.expire(g.session, Hero, 12);
    dawn.owner = 12;
    check(Offer(g, {dawn}).only().amount == 3 && g.saved() == borrowed, "retired holder cannot leak state");
}

static void battles(const char* pack)
{
    const std::string rules = "critical_sorcery\nmagic_resistance\nelemental_ward\nberserker_flies\n";
    Game g(pack, rules);
    Call crit = g.call("critical_sorcery.values.critical", Spell);
    Call ward = g.call("elemental_ward.values.ward", Spell);
    Call resist = g.call("magic_resistance.values.resist", Spell);
    crit.view.base = ward.view.base = resist.view.base = 100;
    crit.view.rank = resist.view.rank = 2;
    auto initial = g.saved();
    check(g.battle(g.session, Enter, &error), "begin a private attempt");
    Offer first(g, {ward, resist, crit});
    check(first.count == 2 && first.branches[0].value == 70 && first.branches[1].value == 45 &&
          first.branches[0].probability == .2 && first.branches[1].probability == .8, "exact forecast");
    const int accepted = first.commit();
    check(accepted >= 0, "select an admitted branch");
    check(g.battle(g.session, Retry, &error), "restart from accepted entry");
    for (int i = 0; i < 10; ++i)
        check(Offer(g, {crit, resist, ward}).branches[0].value == 70, "previews remain pure");
    check(Offer(g, {crit, ward, resist}).commit() == accepted, "retry and order reversal cannot reroll");
    Call fly = g.call("berserker_flies.flock.flies", Melee, 12);
    fly.view.targetHP = 100;
    Offer buzz(g, {fly});
    check(buzz.count == 2 && buzz.commit() >= 0, "the first group attempts a condition");
    fly.subject = 3;
    Offer second(g, {fly});
    check(second.count == 1 && !second.branches[0].count, "split groups share an attempt including misses");
    fly.owner = 13;
    check(Offer(g, {fly}).count == 2, "another target is independent");
    check(g.battle(g.session, EndRound, &error), "advance round");
    fly.owner = 12;
    check(Offer(g, {fly}).count == 2, "fresh chance after the round boundary");
    check(g.battle(g.session, Abandon, &error) && initial == g.saved(), "abandon discards all attempt state");
    check(g.battle(g.session, Enter, &error) && Offer(g, {ward, crit, resist}).commit() == accepted, "repeat attempt");
    check(g.battle(g.session, Settle, &error) && initial != g.saved(), "accepted ticket persists");
    auto checkpoint = g.saved();
    check(checkpoint.size() == initial.size(), "accepted hits do not leave battlefield tickets in the save");
    check(g.battle(g.session, Enter, &error), "start a large second fight");
    for (unsigned i = 0; i < 128; ++i) {
        crit.subject = i;
        check(Offer(g, {crit}).commit() >= 0, "encounter ticket");
    }
    check(g.battle(g.session, Settle, &error) && g.saved().size() == initial.size(),
          "a large fight leaves only the advancing battle number");
    crit.subject = 0;
    check(g.restore(checkpoint), "restore the first settlement");
    std::vector<int> sequence;
    for (int i = 0; i < 120; ++i)
        sequence.push_back(Offer(g, {crit}).commit());
    const auto hits = std::count(sequence.begin(), sequence.end(), 0);
    check(hits > 0 && hits < 120, "both branches reachable");
    check(g.restore(checkpoint), "restore exact counter");
    for (int i = 0; i < 120; ++i)
        check(sequence[i] == Offer(g, {crit}).commit(), "stable saved draw stream");
}

static void places(const char* pack)
{
    Game g(pack, "adventure_cave\nemerald_tower\n");
    auto choose = [&](Call visit, const char* name) {
        const auto& t = g.triggers[visit.trigger];
        int& choice = visit.view.day.choice;
        while (choice < t.choiceCount && std::strcmp(t.choices[choice], name)) ++choice;
        check(choice < t.choiceCount, name);
        return Offer(g, {visit});
    };
    const auto fresh = g.saved();
    Call enter = g.call("adventure_cave.rooms", Visit);
    enter.subject = 1026;
    for (const char* passage : {"fork", "basilisks", "graves"}) {
        Offer challenge = choose(enter, passage);
        const auto& fight = challenge.only();
        check(fight.op == Fight && !std::strcmp(g.encounters[fight.id].name, passage) &&
              challenge.commit() == 0 && g.saved() == fresh, "entering a chamber does not award treasure");
    }
    Call den = g.call("adventure_cave.cave.den", EncounterEnd, enter.subject);
    Call crypt = g.call("adventure_cave.cave.crypt", EncounterEnd, enter.subject);
    den.view.outcome = Loss;
    check(Offer(g, {den}).commit() == 0 && g.saved() == fresh, "a loss leaves the den unclaimed");
    den.view.outcome = crypt.view.outcome = Win;
    enum { Mercury = 1, Sulfur = 3, Crystal = 4, Gems = 5, Gold = 6 };
    auto claim = [&](Call room, int gold, int material) {
        Offer prize(g, {room});
        const auto& result = prize.branches[0];
        check(result.count == 2 && result.effects[0].op == Resource && result.effects[0].id == Gold &&
              result.effects[0].amount == gold && result.effects[1].op == Resource &&
              result.effects[1].id == material && result.effects[1].amount == 5 && prize.commit() == 0,
              "victory settles the correct chamber");
        check(!Offer(g, {room}).branches[0].count, "each chamber pays once at this cave");
    };
    claim(den, 7000, Mercury);
    claim(crypt, 3000, Crystal);
    ++den.owner;
    claim(den, 7000, Mercury);

    Call invoice = g.call("emerald_tower.invoice", Visit);
    invoice.view.day.price[Gems] = g.triggers[invoice.trigger].bill[Gems];
    Offer attack = choose(invoice, "attack");
    const auto& fee = attack.only();
    check(invoice.view.day.price[Gems] == 7 && fee.op == Resource && fee.id == Sulfur && fee.amount == -15,
          "an attack lesson adds sulfur to the standing gem bill");
    ++attack.inputs[0].view.day.price[Gems];
    check(attack.commit() == Stale, "an altered invoice expires the quote");
    check(!choose(invoice, "ability").branches[0].count, "an ability adds no fee to the standing bill");
}

static void troopTrades(const char* pack)
{
    Game workforce(pack, "workforce\n");
    Call retire = workforce.call("workforce.workers", Training, 2);
    retire.view.hero = 1;
    retire.view.day.choice = 5;
    retire.view.day.quantity = retire.view.party.troops[5] = 3;
    Offer hire(workforce, {retire});
    Call payday = workforce.call("workforce.workers", Income, 2);
    check(hire.commit() == 0 && Offer(workforce, {payday}).only().amount == 3,
          "retiring a selected troop kind earns daily wages");

    // A mod can keep a species-wide bonus in script state. Tower upgrades
    // use the game's own creature records and only quote a lesson fee.
    TestPack fixture;
    Game g(fixture.write(R"(return {
        initial=0,
        use=function(q, bonus) return {save=bonus + q.quantity} end,
        value=function(_, bonus) return {op="add",n=bonus} end
    })", R"(return {bindings={
        {rule="policy", owner="species", state={int={0,255}}, at={
            {on="visit", object="magicWell", title="Drill", label="Train", troops={growth=1}, allow={save=true}},
            {on="roster", stat="attack", allow={add=true}}}},
        {name="armor", term={op="add", n=1}, at={{on="roster", stat="defense"}}}
    }})"), "choice");
    Call lesson = g.call("choice.policy", Visit, 5);
    lesson.view.hero = 1;
    lesson.view.day.choice = 5;
    lesson.view.day.quantity = 3;
    lesson.view.party.troops[5] = 20;
    Call stat = g.call("choice.policy", Roster, 5);
    stat.view.base = 10;
    Batch values{&stat, 1, 0, 255};
    int number = -1;
    const auto before = g.saved();
    Offer draft(g, {lesson});
    check(g.project(g.session, &draft, 0, &values, &number, &error) && number == 13 &&
          Offer(g, {stat}).branches[0].value == 10 && g.saved() == before, "preview the proposed state in isolation");
    check(!g.project(g.session, &draft, 1, &values, &number, &error) &&
          !g.project(g.session, &draft, 0, &draft.batch, &number, &error), "project only real outcomes onto derived values");
    Call same[] = {stat, stat};
    Batch twice{same, 2, 0, 255};
    check(!g.project(g.session, &draft, 0, &twice, &number, &error) &&
          std::strstr(error.text, "duplicate"), "a projection cannot count the same source twice");
    Call defense = g.call("choice.armor", Roster);
    defense.view.base = stat.view.base;
    Offer mixed(g, {stat, defense}, false);
    check(std::strstr(error.text, "mixed quantities"), "equal starting numbers do not fuse Attack and Defense");
    same[1] = defense;
    check(!g.project(g.session, &draft, 0, &twice, &number, &error) &&
          std::strstr(error.text, "mixed dependent"), "the same separation applies to hypothetical changes");
    stat.owner = 6;
    check(g.project(g.session, &draft, 0, &values, &number, &error) && number == 10, "another species is unchanged");
    stat.owner = 5;
    check(draft.commit() == 0 && !g.project(g.session, &draft, 0, &values, &number, &error) &&
          Offer(g, {stat}).branches[0].value == 13, "the preview becomes the new base for future decisions once");
    const auto after = g.saved();
    Offer again(g, {lesson});
    check(g.project(g.session, &again, 0, &values, &number, &error) &&
          number == 16 && g.saved() == after, "a later offer projects the cumulative effect");
    check(g.restore(before) && !g.project(g.session, &again, 0, &values, &number, &error), "restore expires a pending forecast");
    lesson.view.day.quantity = 21;
    Offer over(g, {lesson}, false);
    lesson.view.day.quantity = 0;
    Offer empty(g, {lesson}, false);
    lesson.view.day.quantity = 3;
    lesson.owner = 6;
    Offer other(g, {lesson}, false);
    lesson.owner = lesson.view.day.choice = Creatures;
    Offer missing(g, {lesson}, false);
    check(g.saved() == before, "bad troop selections cannot open or change a species record");
}

static void dailyValues(const char* pack)
{
    Game g(pack, "mana_artifacts\nmeditation\ndiplomatic_prices\nleadership\n");
    Call meditation = g.call("meditation.values.meditate", Recovery);
    Call trinkets = g.call("mana_artifacts.values.replenish", Recovery);
    meditation.view.hero = 1;
    meditation.view.base = 5;
    meditation.view.rank = 3;
    meditation.view.party.maxMana = 100;
    meditation.view.party.worn[73] = 1;
    trinkets.view = meditation.view;
    check(Offer(g, {meditation, trinkets}).branches[0].value == 15 &&
          Offer(g, {trinkets, meditation}).branches[0].value == 15, "recovery floor independent of modifier order");
    meditation.view.party.worn[74] = meditation.view.party.worn[75] = 1;
    meditation.view.base = 10;
    trinkets.view = meditation.view;
    check(Offer(g, {meditation, trinkets}).branches[0].value == 22, "flat artifact growth can beat a percentage floor");
    Call medal = g.call("diplomatic_prices.medal", Price);
    Call reduction = g.call("diplomatic_prices.values.bargain", Price);
    medal.view.base = reduction.view.base = 3000;
    reduction.view.rank = 3;
    Call wrong = meditation;
    wrong.view.base = medal.view.base;
    Offer mixed(g, {wrong, medal}, false);
    check(std::strstr(error.text, "mixed quantities"), "equal amounts do not make a price and recovery composable");
    check(Offer(g, {medal, reduction}).branches[0].value == 2250, "passive content and scripted arithmetic compose");
    Call day = g.call("leadership.payday.leadership", Service);
    day.view.day.day = 8;
    day.view.hero = 1;
    day.view.party.skills[6] = 3;
    day.view.party.troops[78] = 50;
    Offer grant(g, {day});
    check(grant.only().id == 78 && grant.only().amount == 3, "the current party authorizes reinforcements");
}

static void aftermath(const char* pack)
{
    Game g(pack, "monster_resources\n");
    const auto fresh = g.saved();
    Call final = g.call("monster_resources.services.camp", EncounterEnd, 16);
    Call search = g.call("monster_resources.services.camp", Visit, 16);
    search.view.hero = 1;
    final.view.worth = 4019;
    for (int outcome : {Retreat, Surrender, Loss}) {
        final.view.outcome = outcome;
        check(Offer(g, {final}).commit() == 0 && g.saved() == fresh, "an escaped hero cannot collect");
    }
    final.view.outcome = Peace;
    check(Offer(g, {final}).commit() == 0, "the native army fled");
    Offer exhausted(g, {search}, false);
    search.view.party.movement = 100;
    Offer claim(g, {search});
    check(claim.branches[0].count == 2 && claim.branches[0].effects[0].amount == -100 &&
          claim.branches[0].effects[1].amount == 200, "a search costs movement and halves loot before rounding");
    g.expire(g.session, Site, 16);
    check(claim.commit() == Stale && g.saved() == fresh, "leaving discards the claim");
    final.view.outcome = Win;
    check(Offer(g, {final}).commit() == 0, "the native battle was won");
    Offer reward(g, {search});
    check(reward.branches[0].effects[1].amount == 401 && reward.commit() == 0 &&
          g.saved() == fresh, "a full claim consumes the saved value");
    Offer twice(g, {search}, false);
}

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    Api unused{};
    const std::string conflict = "project_credit\nmarket_loans\n";
    check(!EraOpenRulesV2(Era::schemaId, sizeof(Api), argv[1], conflict.c_str(), unsigned(conflict.size()), &unused, &error) &&
          std::strstr(error.text, "lender"), "reject rival account providers");
    admission();
    messages(argv[1]);
    accounts(argv[1]);
    battles(argv[1]);
    places(argv[1]);
    troopTrades(argv[1]);
    dailyValues(argv[1]);
    aftermath(argv[1]);
    std::printf("%d compiled rule checks passed\n", checks);
}
