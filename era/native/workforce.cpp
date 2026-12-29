#include "book.h"

namespace Era::Native {
namespace {
constexpr int townScreen=4;

void open(const Book&,const Scenario&,ScenarioResult& r) { r.workers=1; }

void button(const Book&,const ScreenControls& e, ScreenControlsResult& r)
{
    if (e.screen!=townScreen || r.count>=16) return;
    auto& p=r.items[r.count++];
    label(p.name,"Labor");
    label(p.sprite,"peons.def");
    label(p.hint,"Hire local workers (Shift+P)");
    label(p.help,"Retire troops into the town workforce. Their daily wages go to whoever owns this town.");
    p.x=214; p.y=434; p.width=p.height=18;
    p.optional=1;
}

void manage(const Book&,const ScreenCommand& e,ScreenCommandResult& r)
{
    if (e.screen!=townScreen) return;
    if ((e.device==InputLeft && !e.down && !std::strcmp(e.button,"Labor")) ||
        (e.device==InputKeyboard && e.down && e.key==PressP && e.shift && !e.ctrl && !e.alt)) {
        r.action=RequestPanel;
        r.panel=OpenPeons;
    }
}

void hire(const Book& b,const Workforce& e,WorkforceResult& r)
{
    const bool own=std::any_of(std::begin(e.defenders.slots),std::end(e.defenders.slots),
                               [](const auto& s){return s.count>0;});
    const auto& army=own ? e.defenders : e.visitor;
    int groups=0;
    for (const auto& s:army.slots) groups+=s.count>0;
    r.source=WorkerSourceEmpty;
    for (int i=0;i<7;++i) {
        const auto& s=army.slots[i];
        if (s.count<=0 || army.fight[i]<=0 || s.banners || (groups<2 && army.hero>=0)) continue;
        const int earned=b.measure("workforce",Metric::Reward,army.fight[i],0,0,0,INT_MAX,unitsOf(s.unit,s.count));
        if (earned<1 || earned>INT_MAX-e.current) continue;
        auto& option=r.offers[i];
        option.wage=earned;
        label(option.label,std::to_string(s.count)+" "+army.names[i]+"   +"+std::to_string(earned)+" gold/day");
        r.source=own ? WorkerSourceDefenders : WorkerSourceVisitor;
    }
    const std::string wages=std::to_string(e.current)+" gold/day";
    if (r.source==WorkerSourceEmpty)
        label(r.title,"Town workforce   "+wages+"\nNo eligible group. Heroes need troops and banners must be removed first.");
    else
        label(r.title,"Town workforce   "+wages+"\nPermanently retire the selected troops here?");
}

void surplus(const Book& b,const CityCapacity& e,CityCapacityResult& r)
{
    if (e.computer && e.population>r.limit && e.fight>0)
        r.wages=b.measure("workforce",Metric::Growth,e.fight,e.difficulty,0,0,INT_MAX,{0,0,e.population-r.limit});
}

void income(const Book&,const TownIncome& e,TownIncomeResult& r)
{
    // The host stores the accepted wage, including any surplus recruits.
    r.total=int(std::min<int64_t>(INT_MAX,int64_t(r.total)+std::max(0,e.workers)));
}
}

void workforce(Book& b)
{
    b.system("workforce",open,button,manage,hire,income);
    b.metrics("workforce",{Metric::Reward,Metric::Growth});
    b.priority("workforce",onTownIncome,300);
    if (b.has("workforce") && b.has("dwelling_limits")) {
        b.add("workforce",surplus);
        b.priority("workforce",onCityCapacity,-100);
    }
}
}
