// Feed the public compiler and the game different inputs on purpose.
// Rejection at the native boundary must also work for a hand-built pack.
#include <chrono>
#include <filesystem>
#include <fstream>

namespace {
namespace fs = std::filesystem;
using std::string;

class TestPack {
    fs::path directory;
    string name;

    static string entry(const string& type, const string& source)
    {
        const string body = "--!strict\n" + source + "\n";
        return string(type) + " 1 " + std::to_string(body.size()) + "\n" + body;
    }

public:
    TestPack()
    {
        const auto time = std::chrono::steady_clock::now().time_since_epoch().count();
        directory = fs::temp_directory_path() / ("era-rules-" + std::to_string(time));
        check(fs::create_directory(directory), "create private rule fixture directory");
        name = (directory / "trial.pack").string();
    }
    ~TestPack()
    {
        fs::remove(name);
        fs::remove(directory);
    }
    const char* write(const string& code, const string& declaration = "return {bindings={{rule='policy',"
                      "owner='player',state={int={0,5}},at={{on='income',allow={save=true,resource={'gold'}}}}}}}",
                      const string& feature = "choice")
    {
        std::ofstream out(name, std::ios::binary);
        out << "ERA-LUAU-2 " << Era::schemaId << '\n'
            << entry("lib _encounters", "return {undertow={waterElemental=8}}")
            << entry("lib policy", code)
            << entry("mod " + feature, declaration);
        out.close();
        check(bool(out), "write rule fixture");
        return name.c_str();
    }

    void reject(const char* reason, const string& code, const string& declaration, const string& feature = "choice")
    {
        Api unused{};
        check(!EraOpenRulesV2(Era::schemaId, sizeof(Api), write(code, declaration, feature), "", 0, &unused, &error) &&
              !unused.session && std::strstr(error.text, reason), reason);
    }

    void decline(const char* reason, const string& expression)
    {
        Game g(write("return {initial=0, dawn=function(view, old) " + expression + " end}"), "choice");
        const auto before = g.saved();
        Offer bad(g, {g.call("choice.policy", Income)}, false);
        check(std::strstr(error.text, "choice.policy") && std::strstr(error.text, reason), reason);
        check(before == g.saved(), "a refused contribution cannot post a change or consume a draw");
    }
};

static void challenges(TestPack& pack)
{
    const string site = "return {bindings={{rule='policy',owner='site',state='boolean',"
        "at={{on='visit',object='magicWell',title='Well',label='Test',"
        "allow={fight={'undertow'},draw=true,save=true,pool={'movement'}}}}}}}";
    const string policy = R"(
local fight = {op="fight",id="undertow"}
return {initial=false,use=function(q)
    if q.day == 1 then return {save=true,effects={fight}} end
    if q.day == 2 then return {effects={fight,{op="pool",id="movement",delta=-100}}} end
    if q.day == 3 then return {draw={{weight=1000},{weight=1,value={effects={fight}}}}} end
    return {effects={fight}}
end})";
    auto charged = site;
    charged.insert(charged.find("allow="), "bill={gold=1},");
    pack.reject("automatic charge", policy, charged);
    Game g(pack.write(policy, site), "choice");
    const auto before = g.saved();
    auto c = g.call("choice.policy", Visit, 82);
    for (int day = 1; day <= 3; ++day) {
        c.view.day.day = day;
        Offer bad(g, {c}, false);
        check(std::strstr(error.text, day == 3 ? "cannot be drawn" : "cannot also take payment"),
              "a challenge is its own decision");
    }
    c.view.day.day = 4;
    ++c.view.day.price[6];
    Offer billed(g, {c}, false);
    check(std::strstr(error.text, "cannot also take payment"), "a dynamic invoice cannot ride on a challenge");
    --c.view.day.price[6];
    auto another = c;
    ++another.owner;
    Offer mixed(g, {c, another}, false);
    check(std::strstr(error.text, "separate decision"), "multiple encounters cannot share one acceptance");
    Offer legal(g, {c});
    check(legal.only().op == Fight && legal.commit() == 0 && g.saved() == before,
          "only accepting a result may settle a challenge");
}

static void visitIntervals(TestPack& pack)
{
    // One building, two unrelated services and no script-owned state.
    Game g(pack.write(
        "return {initial=nil,use=function() return {effects={{op='resource',id='wood',delta=1}}} end}",
        "return {bindings={"
        "{name='delivery',rule='policy',at={{on='visit',object='magicWell',title='Port',label='Collect',"
        "interval=7,allow={resource={'wood'}}}}},"
        "{name='trade',rule='policy',at={{on='visit',object='magicWell',title='Port',label='Trade',"
        "interval=28,allow={resource={'wood'}}}}}}}"), "choice");
    Call week = g.call("choice.delivery", Visit), month = g.call("choice.trade", Visit);
    week.subject = month.subject = 513;
    week.view.day.day = month.view.day.day = 6;
    auto empty = g.saved();
    Offer first(g, {week}), second(g, {month});
    check(g.saved() == empty, "inspection does not spend the visit");
    check(first.commit() == 0 && second.commit() == Stale, "visit approval expires the older quote");
    auto firstWeek = g.saved();
    Offer closed(g, {week}, false);
    check(!*error.text && empty != firstWeek, "a stateless weekly service has an engine-owned visit");
    check(Offer(g, {month}).commit() == 0, "the monthly service is independently open");
    auto both = g.saved();
    Call other = month;
    ++other.subject;
    check(Offer(g, {other}).commit() == 0, "a different instance has its own calendar");
    week.view.day.day = month.view.day.day = 8;
    Offer later(g, {month}, false);
    check(Offer(g, {week}).commit() == 0, "Monday reopens only the weekly service");
    check(g.restore(both) && g.saved() == both, "both site intervals survive reload");
    Offer locked(g, {month}, false);
    Offer nextWeek(g, {week});
    g.expire(g.session, Site, week.subject);
    check(nextWeek.commit() == Stale && g.saved() == empty, "removing a site releases all of its visit slots");
    check(g.restore(firstWeek) && Offer(g, {month}).commit() == 0, "reload cannot revive a different cooldown");
    month.view.day.day = 29;
    check(Offer(g, {month}).commit() == 0, "first day of a new month");
    auto good = g.saved(), bad = good;
    bad.back() = char(255);
    check(!g.restore(bad) && g.saved() == good, "reject an impossible saved period atomically");
    bad = good;
    bad[bad.size() - 9] = char(127);
    check(!g.restore(bad) && g.saved() == good, "reject a visit for an unknown attachment");
    month.subject = 2 * 1024 * 1024;
    Offer invalid(g, {month}, false);
    check(std::strstr(error.text, "owner") && g.saved() == good, "a visit requires a legal site");
}

static void admission()
{
    TestPack pack;
    challenges(pack);
    visitIntervals(pack);
    const string grants = "return {bindings={{rule='policy',at={{on='income',allow={resource={'gold'}}}}}}}";
    const string valid = "return {initial=nil,dawn=function() return nil end}";
    // The disabled pack also binds every message. The hand-built input
    // must not change the arguments, leave one unused or invent a slot.
    const string claim = "return {builtin=true,messages={captured={fields={'town'},pieces=";
    pack.reject("unused argument", valid, claim + "{'treasury'}}}}", "treasury_spoils");
    pack.reject("integer out of bounds", valid, claim + "{1}}}}", "treasury_spoils");
    pack.reject("treasury_spoils captured expected message argument town", valid,
                "return {builtin=true,messages={captured={fields={'gold:int'},pieces={0}}}}", "treasury_spoils");
    pack.reject("unexpected built-in messages", valid, "return {messages={},bindings={}}");
    pack.reject("invalid receipt field", valid,
                "return {bindings={{rule='policy',owner='player',state={record={gold={int={0,7}}}},"
                "receipt={fields={'gold'},pieces={0}},at={{on='income',allow={save=true}}}}}}");
    pack.reject("unexpected field", valid, "return {bindings={{rule='policy',priority=500}}}");
    pack.reject("literal", valid, "local x = {} return x");
    pack.reject("duplicate field", valid, "return {bindings={},bindings={}}");
    pack.reject("cyclic rule import", "return require('./policy')", grants);
    pack.reject("expected a local rule import", "return require('../scripts/api')", grants);
    pack.reject("global", "return os", grants);
    pack.reject("global", "return _G", grants);
    pack.reject("ipairs", "for k,v in {} do end " + valid, grants);
    pack.reject("duplicate literal key", "return {initial=1, initial=2}", grants);
    pack.reject("method declarations", "return {initial=nil, dusk=function() end}", grants);
    pack.reject("method", "return {initial=nil, onVisit=function() end}", grants);
    pack.reject("state does not match", "return {initial=false,dawn=function() end}", grants);
    pack.reject("state does not match", "return {initial=1,dawn=function() end}",
        "return {bindings={{rule='policy',owner='player',state={oneOf={{int={1,2}},{int={0,3}}}},"
        "at={{on='income',allow={save=true}}}}}}");
    pack.reject("no writable state", valid,
        "return {bindings={{rule='policy',at={{on='income',allow={save=true}}}}}}");
    pack.reject("roster and attribute terms must name a stat", valid,
        "return {bindings={{rule='policy',at={{on='roster',allow={add=true}}}}}}");
    pack.reject("roster and attribute terms must name a stat", valid,
        "return {bindings={{rule='policy',at={{on='physical',stat='attack',allow={add=true}}}}}}");
    pack.reject("not a recruitment price", valid,
        "return {bindings={{rule='policy',at={{on='roster',stat={cost='mithril'},allow={add=true}}}}}}");
    pack.reject("creature tier", valid,
        "return {bindings={{rule='policy',at={{on='roster',stat='defense',rank=7,allow={add=true}}}}}}");
    pack.reject("common to all armies", valid,
        "return {bindings={{rule='policy',at={{on='roster',stat='health',skill='wisdom',allow={add=true}}}}}}");
    pack.reject("treasury", valid,
        "return {bindings={{rule='policy',at={{on='income',allow={recruit={'rogue'}}}}}}}");
    pack.reject("cannot inspect a hero", valid,
        "return {bindings={{rule='policy',at={{on='income',skill='estates',allow={resource={'gold'}}}}}}}");
    pack.reject("levels are derived", valid,
        "return {bindings={{rule='policy',at={{on='service',allow={advance={'level'}}}}}}}");
    pack.reject("progression cycle", "return {initial=nil,gain=function() end}",
        "return {bindings={{rule='policy',at={{on='gain',track='level',allow={advance={'experience'}}}}}}}");
    pack.reject("signed loan", valid,
        "return {bindings={{rule='policy',at={{on='market',label='Loan',allow={draw=true,resource={'gold'}}}}}}}");

    pack.decline("ungranted resource", "return {save=3,effects={{op='resource',id='wood',delta=1}}}");
    pack.decline("ungranted pool", "return {effects={{op='pool',id='movement',delta=100}}}");
    pack.decline("integer", "return {save=0.25}");
    pack.decline("integer", "return {save=0/0}");
    pack.decline("integer", "return {save=2^31}");
    pack.decline("state does not match", "return {save=6}");
    pack.decline("state does not match", "return {save=false}");
    pack.decline("unexpected field", "return {save=3,price=0}");
    pack.decline("unexpected field", "return {effects={{op='resource',id='gold',delta=1,player=2}}}");
    pack.decline("empty delta", "return {effects={{op='resource',id='gold',delta=0}}}");
    pack.decline("ungranted distribution", "return {draw={{weight=1,value={save=1}},{weight=1}}}");
    pack.decline("list has a hole", "return {effects={[2]={op='resource',id='gold',delta=2}}}");
    pack.decline("nesting", "local t={} t.save=t return t");
    pack.decline("plain data", "return {save=function() end}");
    pack.decline("readonly", "view.funds.gold = 10 return {save=1}");
    pack.reject("weighted draw", "local x = math.random " + valid, grants);
    pack.reject("math.noise", "local x = math['noise'] " + valid, grants);
    pack.decline("nil value", "local m=math return {save=m.random(1,4)}");
    pack.decline("budget", "while true do end");
    pack.decline("memory", "return {effects=table.create(1000000,1)}");

    // Even the unlikely branch must be legal. A failed evaluation must
    // leave the next valid command usable in the very same session.
    const string lottery = R"(
local n = 0
local function earn(view, old)
    n += 1
    local asset = if view.day == 1 then "wood" else "gold"
    return {draw={
        {weight=99,value={save=old+n}},
        {weight=1,value={effects={{op="resource",id=asset,delta=1}}}},
    }}
end
return {initial=0, dawn=earn}
)";
    const string declaration = "return {bindings={{rule='policy',owner='player',state={int={0,1}},"
                               "at={{on='income',allow={save=true,draw=true,resource={'gold'}}}}}}}";
    Game g(pack.write(lottery, declaration), "choice");
    Call day = g.call("choice.policy", Income);
    const auto pristine = g.saved();
    Offer bad(g, {day}, false);
    check(std::strstr(error.text, "ungranted resource") && g.saved() == pristine, "check even a one percent reward");
    day.view.day.day = 2;
    for (int i = 0; i < 4; ++i) {
        Offer peek(g, {day});
        check(peek.count == 2 && peek.branches[1].probability == 0.01 && g.saved() == pristine,
              "previews share no mutable upvalues, records or rolls");
    }
    Call other = day;
    ++other.subject;
    Offer clash(g, {day, other}, false);
    check(std::strstr(error.text, "competing state") && g.saved() == pristine, "one writer per record");
    other.owner = 8;
    Offer missing(g, {other}, false);
    check(std::strstr(error.text, "invalid state owner"), "no ninth player");
    std::vector<Call> calls;
    for (int i = 0; i < 8; ++i) {
        Call individual = day;
        individual.owner = unsigned(i);
        calls.push_back(individual);
    }
    Offer all(g, calls);
    check(all.count == MaxBranches && all.commit() >= 0 && g.saved() != pristine, "all 256 combinations fit");
    check(g.restore(pristine), "reload the empty ledger");
    Game revised(pack.write("return {initial=0, dawn=function() return {save=1} end}"), "choice");
    check(!revised.restore(pristine), "same labels with changed behavior cannot read the old ledger");
}
}
