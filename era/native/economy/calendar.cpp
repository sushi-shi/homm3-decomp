#include "../book.h"

namespace Era::Native {
namespace {
int sample(const Book& game,const std::vector<int>& choices)
{
    return choices.empty() ? -1 : choices[game.roll(0,int(choices.size())-1)];
}

bool eligible(const CalendarPlan& e,int id,int ceiling)
{
    return unsigned(id)<197 && e.ordinary[id] && e.wandering[id]>0 && unsigned(e.levels[id])<=6 &&
           e.values[id]>0 && e.values[id]<=ceiling;
}

// Choose a player, one hero, then a distinct species. Splitting a stack
// across seven slots must not buy seven chances at a week bonus.
int deployed(const Book& b,const CalendarPlan& e,int ceiling)
{
    std::array<std::vector<int>,156> roster;
    std::array<std::vector<int>,8> leaders;
    std::vector<int> seats;
    for (int h=0;h<156;++h) {
        const int owner=e.owners[h];
        if (unsigned(owner)>=8 || !e.alive[owner]) continue;
        auto& types=roster[h];
        for (int slot=0;slot<7;++slot) {
            const int id=e.troops[7*h+slot];
            if (eligible(e,id,ceiling) && std::find(types.begin(),types.end(),id)==types.end())
                types.push_back(id);
        }
        if (!types.empty()) leaders[owner].push_back(h);
    }
    for (int i=0;i<8;++i)
        if (!leaders[i].empty()) seats.push_back(i);
    const int player=sample(b,seats);
    return player<0 ? -1 : sample(b,roster[sample(b,leaders[player])]);
}

void schedule(const Book& b,const CalendarPlan& e,CalendarPlanResult& r)
{
    if (e.phase==CalendarDrawSeer || e.story.requested) return;
    if (e.phase==CalendarDrawSample) r.kind=CalendarKindMonster;
    else if (e.grail) r.kind=CalendarKindInferno;
    else if (e.current==CalendarKindMonster) r.kind=CalendarKindResource;
    else if (e.current==CalendarKindResource) r.kind=CalendarKindPlayer;
    else r.kind=CalendarKindMonster;
    if (e.phase==CalendarDrawRefresh && r.kind==e.pending) {
        r.decision=CalendarDecisionKeep;
        return;
    }
    r.decision=CalendarDecisionSet;
    if (r.kind==CalendarKindResource) {
        r.subtype=b.roll(0,6);
        return;
    }
    if (r.kind==CalendarKindInferno) {
        r.subtype=creature::imp;
        return;
    }
    int ceiling=e.values[creature::azureDragon];
    if (ceiling<=0) ceiling=INT_MAX;
    if (r.kind==CalendarKindPlayer) {
        r.subtype=deployed(b,e,ceiling);
        if (r.subtype>=0) return;
        ceiling=(e.values[creature::bloodDragon]>0 ? e.values[creature::bloodDragon] : 12000)-1;
    }
    int last=-1;
    if (e.current==CalendarKindMonster || e.current==CalendarKindPlayer) last=e.subject;
    else if (e.previous==CalendarKindMonster || e.previous==CalendarKindPlayer) last=e.preceding;
    std::vector<int> choices;
    for (int i=0;i<197;++i)
        if (eligible(e,i,ceiling) && i!=last) choices.push_back(i);
    if (choices.empty() && eligible(e,last,ceiling)) choices.push_back(last);
    r.subtype=sample(b,choices);
    if (r.subtype<0) r.decision=CalendarDecisionPass;
}

void describe(const Book& b,const Calendar& e,CalendarResult& r)
{
    if (e.phase==CalendarPhaseNotice) {
        std::string text=e.first ? "No special week has started." : e.report;
        if (*e.seer && b.has("mysticism"))
            text+="\n\n"+b.text.mysticism.weekReminder(str::hero{e.seer},str::forecast{e.next});
        label(r.text,text);
        return;
    }
    if (e.kind==CalendarKindOrdinary) return;
    const char* rule=b.has("wandering_weeks") ? "wandering_weeks" : "monster_weeks";
    if (e.kind==CalendarKindResource) {
        static constexpr const char* names[]={"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold"};
        if (unsigned(e.subtype)>=7) return;
        const auto material=priceOf(e.subtype);
        r.production=b.measure(rule,Metric::Growth,1,0,e.week,1,100,material);
        r.placements=b.measure(rule,Metric::Limit,e.width,0,e.week,0,48,material);
        r.minimum=b.measure(rule,Metric::Reward,3,0,e.week,1,4095,material);
        r.maximum=b.measure(rule,Metric::Reward,6,0,e.week,r.minimum,4095,material);
        const std::string title=std::string("Week of ")+names[e.subtype];
        label(r.forecast,title);
        std::string report=title+"\nMines producing this resource ";
        if (r.production==1) report+="keep their usual output.";
        else if (r.production==2) report+="double their output.";
        else report+="yield "+std::to_string(r.production)+" times their usual output.";
        if (r.placements) report+=" New supplies appear on the map.";
        label(r.report,report);
        return;
    }
    const auto troops=unitsOf(e.subtype);
    std::string title=std::string("Week of the ")+e.single;
    std::string report=title+"\n"+e.plural;
    if (e.kind==CalendarKindInferno) {
        r.companion=creature::familiar;
        report+=" and "+std::string(e.familiars);
    }
    static constexpr const char* stats[]={"Attack","Defense","Min damage","Max damage","Health","Speed","Growth"};
    for (int i=0;i<7;++i) {
        if (e.stats[i]<=0) continue;
        r.extra[i]=b.measure(rule,i==6 ? Metric::Growth : Metric::Power,e.stats[i],0,e.week,0,1000000,troops);
        if (r.extra[i]) report+="\n"+std::string(stats[i])+" +"+std::to_string(r.extra[i]);
    }
    label(r.forecast,title);
    label(r.report,report);
    if (e.value>=(e.dragon>0 ? e.dragon : 12000) || e.subtype==creature::ghost) return;
    r.refugees=1;
    r.placements=b.measure(rule,Metric::Limit,e.width,0,e.week,0,48,troops);
    const int growth=int(std::clamp<int64_t>(int64_t(e.stats[6])+r.extra[6],0,INT_MAX));
    r.minimum=r.maximum=b.measure(rule,Metric::Reward,growth,0,e.week,1,4095,troops);
    r.wandering=b.has("wandering_weeks");
    r.hostility=4;
    r.ceiling=10;
    if (e.banner) r.bannerOdds=10;
}

void endTurn(const Book&,const ScreenCommand& e,ScreenCommandResult& r)
{
    if (e.screen==0 && e.device==InputRight && e.down && e.role==TargetEndTurn) {
        r.action=RequestPanel;
        r.panel=OpenWeek;
    }
}

void mobilize(const Book& b,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseReady || (e.subject!=TurnSubjectSummary && e.subject!=TurnSubjectStock)) return;
    if (e.weekday!=b.measure("military_duty",Metric::Duration,0,0,0,1,7)) return;
    if (e.subject==TurnSubjectSummary) {
        r.walk=WalkDwellings;
        r.compare=creature::bloodDragon;
        return;
    }
    const auto& s=e.stock;
    if (s.faction<0 || s.faction!=s.townType || (s.unit!=s.basic && s.unit!=s.upgraded)) return;
    if (s.fight>=b.measure("military_duty",Metric::Limit,s.comparison)) return;
    if (s.upgradeBuilt)
        r.send=s.upgradedCount<=SHRT_MAX-s.count ? StockOrderKindUpgraded : StockOrderKindHold;
    else if (s.basicBuilt && s.unit==s.basic)
        r.send=s.basicCount<=SHRT_MAX-s.count ? StockOrderKindBasic : StockOrderKindHold;
}

void policy(const Book& b,const FactionSetup&,FactionSetupResult& r)
{
    r.options.estates |= b.selected("town_estates");
    r.options.estatesII |= b.selected("estate_income");
    r.options.learning |= b.selected("daily_learning");
}
}

void calendar(Book& b)
{
    b.system("military_duty",mobilize);
    b.metrics("military_duty",{Metric::Duration,Metric::Limit});
    b.priority("military_duty",onTurn,2000);
    for (const char* rule:{"monster_weeks","wandering_weeks"}) {
        b.system(rule);
        b.metrics(rule,{Metric::Power,Metric::Growth,Metric::Limit,Metric::Reward});
    }
    if (b.has("monster_weeks") || b.has("wandering_weeks")) {
        b.add("calendar",schedule);
        b.add("calendar",describe);
        b.add("calendar",endTurn);
        b.priority("calendar",onScreenCommand,600);
    }
    if (b.selected("town_estates") || b.selected("estate_income") || b.selected("daily_learning"))
        b.add("curriculum",policy);
}
}
