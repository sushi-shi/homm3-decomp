#include "../book.h"
#include <climits>
#include <cstdlib>
#include <iterator>

namespace Era::Native {
namespace {
using std::string;
using resource::gold;

enum Site {
    Dwelling=3, Merchant=8, Tower=9, Air=14, Water=18, Altar=20,
    Stones=21, Earth=23, Alms=24, Fire=29, Academy=32, Palace=33,
    Skull=50, Market=51, School=62, Mirror=66
};

constexpr const char* primary[]{"Attack","Defense","Spell Power","Knowledge"};
constexpr const char* goods[]{"wood","mercury","ore","sulfur","crystal","gems","gold","mithril"};
constexpr const char* towns[]{"Castle","Rampart","Tower","Inferno","Necropolis","Dungeon",
                              "Stronghold","Fortress","Conflux","Neutral"};
constexpr int floorFor(int stat) { return stat<2 ? 0 : 1; }

int mushroomSchool(int id)
{
    switch (id) {
    case Air: return skill::airMagic;
    case Water: return skill::waterMagic;
    case Earth: return skill::earthMagic;
    case Fire: return skill::fireMagic;
    default: return -1;
    }
}

template<Site S> bool isSite(int id)
{
    return S==Air ? mushroomSchool(id)>=0 : id==S;
}

struct Caption {
    string name, hint;
};

Caption describeSite(const Book& b,int id)
{
    const auto& t=b.text;
    auto caption=[](const auto& site) { return Caption{site.name(),site.hint()}; };
    switch (id) {
    case Dwelling: return caption(t.mysterious_dwelling);
    case Merchant: return caption(t.junk_merchant);
    case Tower: return caption(t.arcane_tower);
    case Air: return {t.magic_mushrooms.airName(),t.magic_mushrooms.airHint()};
    case Water: return {t.magic_mushrooms.waterName(),t.magic_mushrooms.waterHint()};
    case Altar: return caption(t.transformation_altar);
    case Stones: return caption(t.summoning_stones);
    case Earth: return {t.magic_mushrooms.earthName(),t.magic_mushrooms.earthHint()};
    case Alms: return caption(t.alms_house);
    case Fire: return {t.magic_mushrooms.fireName(),t.magic_mushrooms.fireHint()};
    case Academy: return caption(t.battle_academy);
    case Palace: return caption(t.palace_of_dreams);
    case Skull: return caption(t.living_skull);
    case Market: return caption(t.market_of_time);
    case School: return caption(t.school_of_wizardry);
    case Mirror: return caption(t.mirror);
    default: throw std::logic_error("unknown landmark");
    }
}

template<Site S> void describe(const Book& b,const Landmark& e,LandmarkResult& r)
{
    if (!isSite<S>(e.id)) return;
    const auto site=describeSite(b,e.id);
    label(r.name,site.name);
    label(r.hint,site.hint);
    r.weekly=S==Tower || S==Altar;
}

void refuse(VisitResult& r,const string& reason)
{
    r.reply=VisitReplyRefuse;
    label(r.prompt,reason);
}

void next(VisitResult& r,int phase,int action=VisitAgain)
{
    r.action=action;
    r.phase=phase;
}

void ask(VisitResult& r,int phase,const string& question)
{
    next(r,phase,VisitAsk);
    label(r.prompt,question);
}

void charge(VisitResult& r,int price)
{
    r.payment.change[gold]=-price;
    r.refreshFunds=price!=0;
}

bool roomInPack(const Visit& e)
{
    for (const auto& item:e.items)
        if (item.id<0) return true;
    return false;
}

bool allowedItem(const Visit& e,int id)
{
    return id>=7 && id<=item::gateKey && id!=item::highlightedSlot && id!=item::artifactLock &&
           !e.banned[id] && e.prices[id]>=0;
}

// A menu carries a subject and a second part of the quote (slot, rank or
// price). Reconstruct it after the dialog. Paging never accepts a trade.
struct Row {
    int id, detail;
    string text;
    int score=0;
};
using Rows = std::vector<Row>;

int pick(const Visit& e,VisitResult& r,int phase,const string& title,const Rows& rows)
{
    constexpr int previous=10001, more=10002, page=9;
    if (rows.empty()) {
        refuse(r,"Nothing is available.");
        return -1;
    }
    int start=0;
    if (!e.human) {
        int best=-1;
        for (int i=0;i<int(rows.size());++i)
            if (rows[i].score>0 && (best<0 || rows[i].score>rows[best].score)) best=i;
        if (best<0) r.reply=VisitReplyRefuse;
        return best;
    }
    if (e.phase==phase) {
        const auto key=e.selection;
        if (key.id==previous || key.id==more)
            start=e.memo[3]+(key.id==more ? page : -page);
        else {
            for (int i=0;i<int(rows.size());++i)
                if (rows[i].id==key.id && rows[i].detail==key.slot) return i;
            refuse(r,"The offer has changed.");
            return -1;
        }
    }
    if (start<0 || start>=int(rows.size())) start=0;
    r.memo[3]=start;
    next(r,phase,VisitMenu);
    label(r.prompt,title);
    int n=0;
    auto add=[&](int id,int detail,const string& text) {
        r.keys[n]={id,detail};
        label(r.choices[n++],text);
    };
    for (int i=start;i<int(rows.size()) && i<start+page;++i)
        add(rows[i].id,rows[i].detail,rows[i].text);
    if (start) add(previous,0,"Previous page");
    if (start+page<int(rows.size())) add(more,0,"Next page");
    return -1;
}

// Merge first, then reserve an empty slot. The whole order is submitted
// together so a partial fit never takes money or discards another stack.
bool recruit(const Visit& e,VisitStack (&edits)[7],int unit,int count)
{
    if (unsigned(unit)>=197 || e.costs[unit]<0 || count<=0) return false;
    int empty=-1;
    for (int i=0;i<7;++i) {
        auto& order=edits[i];
        const auto& troop=e.troops[i];
        if ((order.kind==VisitUnitRecruit ? order.unit : troop.unit)==unit &&
            int64_t(troop.count)+order.count+count<=INT_MAX) {
            if (troop.count) order.kind=VisitUnitAdjust;
            order.count+=count;
            return true;
        }
        if (empty<0 && !troop.count && !order.kind) empty=i;
    }
    if (empty<0) return false;
    edits[empty]={VisitUnitRecruit,unit,count};
    return true;
}

void appendLine(string& list,const string& line)
{
    if (!list.empty()) list+='\n';
    list+=line;
}

void charity(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.alms_house;
    if (e.personal[0]) return refuse(r,text.alreadyServed());
    if (e.movement<=0) return refuse(r,text.comeBack());
    if (e.phase && e.choice!=1) { r.reply=VisitReplyCancel; return; }
    string list;
    int gifts=0;
    for (int i=0;i<=gold;++i)
        if (!e.wallet.resources[i]) {
            int amount=i==gold?100:1;
            gifts|=1<<i;
            appendLine(list,text.resource(num::amount{amount}, str::resource{goods[i]}));
            r.payment.change[i]=amount;
        }
    const int training=b.measure("alms_house",Metric::Power,0,0,0,1,99);
    for (int i=0;i<4;++i)
        if (e.base[i]==floorFor(i) && std::max(e.base[i],e.power[i])<=99-training) {
            gifts|=1<<(7+i);
            appendLine(list,text.training(num::points{training}, str::skill{primary[i]}));
            r.power[i]=training;
        }
    if (e.experience<b.measure("alms_house",Metric::Limit,0)) {
        gifts|=1<<11;
        r.experience=b.measure("alms_house",Metric::Reward,0,0,0,1,INT_MAX-std::max(0,e.experience));
        appendLine(list,text.experience(r.experience));
    }
    if (!gifts) return refuse(r,text.noNeed());
    if (e.human && !e.phase) {
        ask(r,1,text.accept(str::gifts{list}, num::movement{e.movement}));
        r.memo[0]=gifts;
        r.memo[1]=e.movement;
        r.memo[2]=r.experience;
        return;
    }
    if (e.human && (e.memo[0]!=gifts || e.memo[1]!=e.movement || e.memo[2]!=r.experience))
        return refuse(r,text.needsChanged());
    r.movement=0;
    r.personal[0]=1;
    r.refreshFunds=1;
}

// Each of twelve directed exchanges has a five-bit counter. Both words
// of counters are local to the open tower dialog.
int pairIndex(int gain,int loss) { return 3*gain+loss-(loss>gain); }

void exchange(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.arcane_tower;
    enum { Pair=1, Amount, Continue };
    if (e.state[0]==e.week && !e.memo[2])
        return refuse(r,text.closed());
    const int allowance=b.measure("arcane_tower",Metric::Limit,0,0,0,1,31);
    Rows rows;
    for (int gain=0;gain<4;++gain) {
        for (int loss=0;loss<4;++loss) {
            if (gain==loss) continue;
            const int pair=pairIndex(gain,loss);
            const int spent=(e.memo[pair/6]>>(5*(pair%6)))&31;
            int limit=std::min({allowance-spent,e.base[loss]-floorFor(loss),99-e.base[gain],99-e.power[gain]});
            if (limit<=0) continue;
            rows.push_back({1+gain*4+loss,limit,text.trade(str::from{primary[loss]},
                num::limit{limit}, str::to{primary[gain]}),
                            e.base[loss]-e.base[gain]-1});
        }
    }
    if (rows.empty()) return refuse(r,text.unavailable());
    int i=-1;
    if (e.phase==Amount) {
        for (int j=0;j<int(rows.size());++j)
            if (rows[j].id==e.selection.id && rows[j].detail==e.selection.slot) i=j;
        if (i<0 || e.value<=0 || e.value>rows[i].detail) return refuse(r,text.tradeChanged());
    } else {
        i=pick(e,r,Pair,e.memo[2] ? text.another() : text.chooseTrade(),rows);
        if (i<0) return;
        if (e.human) {
            r.maximum=rows[i].detail;
            label(r.prompt,text.points(rows[i].text));
            next(r,Amount,VisitAmount);
            return;
        }
    }
    const int gain=(rows[i].id-1)/4, loss=(rows[i].id-1)%4;
    const int amount=e.human ? e.value : std::min(rows[i].detail,(e.base[loss]-e.base[gain])/2);
    r.power[gain]=amount;
    r.power[loss]=-amount;
    r.state[0]=e.week;
    r.closed=1;
    if (e.human) {
        const int pair=pairIndex(gain,loss);
        r.memo[pair/6]+=amount<<(5*(pair%6));
        r.memo[2]=1;
        next(r,Continue);
    }
}

void mushroom(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.magic_mushrooms;
    const int school=mushroomSchool(e.site);
    if (e.personal[0]>e.day) return refuse(r,text.stillActive());
    if (e.mastery[school]>=3) return refuse(r,text.alreadyExpert());
    r.skill=school;
    r.rank=3;
    r.temporary=1;
    r.personal[0]=e.week*7+1;
    label(r.prompt,text.learned(num::day{r.personal[0]}, str::school{b.name(thingSkill,school)}));
    r.pictures[0]={20,3*school+5};
}

bool machine(int id)
{
    return id==skill::ballistics || id==skill::artillery || id==skill::firstAid;
}

void forget(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.market_of_time;
    if (!e.human) { r.reply=VisitReplyRefuse; return; }
    const int price=b.measure("market_of_time",Metric::Cost,0);
    const int movement=b.measure("market_of_time",Metric::Duration,0);
    if (e.movement<movement || e.wallet.resources[gold]<price)
        return refuse(r,text.fee(num::gold{price}, num::movement{movement}));
    Rows rows;
    for (int id=0;id<28;++id) {
        if (!e.mastery[id] || (e.warfare && machine(id) && e.warfare!=id)) continue;
        rows.push_back({id+1,e.mastery[id],e.warfare==id && machine(id) ? text.warfare() : b.name(thingSkill,id)});
    }
    if (rows.empty()) return refuse(r,text.noSkills());
    if (e.phase==2) {
        if (e.choice!=1) { r.reply=VisitReplyCancel; return; }
        for (const auto& row:rows) {
            if (row.id!=e.selection.id || row.detail!=e.selection.slot) continue;
            charge(r,price);
            r.movement=e.movement-movement;
            r.skill=row.id-1;
            r.rank=0;
            return;
        }
        return refuse(r,text.skillChanged());
    }
    const int choice=pick(e,r,1,text.pickSkill(num::gold{price}, num::movement{movement}),rows);
    if (choice<0) return;
    ask(r,2,text.confirm(num::gold{price}, num::movement{movement}, str::skill{rows[choice].text}));
    r.pictures[0]={20,3*(rows[choice].id-1)+rows[choice].detail+2};
}

enum MapKind { CreatureBank=16, MarlettoTower=23, RallyFlag=64 };

void marketSites(const Book& b,const MapScan& e,MapScanResult& r)
{
    if (e.stage!=SiteStageReplace ||
        !(b.has("wogify") || b.has("wogify_light") || b.has("wogify_dense"))) return;
    r.kinds[r.count++]=MarlettoTower;
    r.kinds[r.count++]=RallyFlag;
    r.kinds[r.count++]=CreatureBank;
}

void marketPlacement(const Book& b,const MapSite& e,MapSiteResult& r)
{
    if (e.stage==SiteStageReplace && (e.object==MarlettoTower || e.object==RallyFlag ||
        (e.object==CreatureBank && (e.subtype==2 || e.subtype==3))) && b.roll(1,10)==1)
        r.action=SiteActionMarket;
}

constexpr int tuition=3000;
constexpr int spellPrices[70]{
    700,300,500,400,100,400,2000,1000,2000,2000,
    300,300,300,200,600,600,800,1000,2000,1700,
    700,600,1000,1500,500,400,1700,500,300,800,
    100,100,100,100,1000,600,500,600,2000,1200,
    1500,600,500,500,700,600,400,600,1700,200,
    500,200,200,800,800,800,500,1800,1300,1700,
    300,800,1000,800,100,1500,1200,1200,1200,1200
};

int spellTier(int day) { return int(int64_t(day)*11/7%4)+1; }

const char* schoolFor(int stat) { return stat<2 ? "battle_academy" : "school_of_wizardry"; }

int primaryCost(const Book& b,int stat,int base)
{
    return b.measure(schoolFor(stat),Metric::Cost,0,std::max(0,base-floorFor(stat)));
}

int primaryGain(const Book& b,int stat)
{
    return b.measure(schoolFor(stat),Metric::Power,0,0,0,1,99);
}

template<Site S> void lessons(const Book& b,const Lessons& e,LessonsResult& r)
{
    if (e.site!=S) return;
    constexpr int martial[]{skill::archery,skill::leadership,skill::luck,skill::ballistics,
        skill::tactics,skill::artillery,skill::offence,skill::armorer};
    constexpr int arcane[]{skill::wisdom,skill::mysticism,skill::eagleEye,skill::fireMagic,skill::airMagic,
        skill::waterMagic,skill::earthMagic,skill::scholar,skill::intelligence,skill::sorcery,
        skill::wisdom,skill::fireMagic,skill::airMagic,skill::waterMagic,skill::earthMagic};
    constexpr int weapons[]{7,8,9,10,11,18,19,20,21,22,31,38,39,40,60,91,146,147,148,152,154};
    std::vector<int> stock;
    if (S==Academy) {
        for (int id:weapons)
            if (e.prices[id]>=0) stock.push_back(id);
    } else {
        for (int id=0;id<70;++id)
            if (e.level[id]==spellTier(e.day)) stock.push_back(id);
    }
    // The map's school valuation reads the skill from the low five bits.
    // Index zero in the upper part means there is no eligible stock.
    r.today=S==Academy ? martial[b.roll(0,7)] : arcane[b.roll(0,14)];
    if (!stock.empty()) r.today+=32*(1+stock[b.roll(0,int(stock.size())-1)]);
}

enum Course { Primary, Secondary, Equipment, DailySpell, Spellbook, Copy };

struct Lesson {
    Course course;
    int id, price;
    ScrollSource source;
};

template<class Messages> void teach(const Book& b,const Visit& e,VisitResult& r,const Messages& text)
{
    const bool magic=e.site==School;
    const bool copied=magic && e.personal[1]==e.day;
    const bool studied=e.personal[0]==e.day;
    const int purse=e.wallet.resources[gold];
    const int wisdom=e.mastery[skill::wisdom];
    const int catalog=e.state[0]==e.day ? e.state[1] : 0;
    Rows rows;
    std::vector<Lesson> offers;
    auto offer=[&](Course kind,int subject,int price,const string& name,int score,int stamp,
                   ScrollSource source=ScrollSource{-1,0}) {
        int id=1+int(kind)*200+subject;
        const string quote=purse<price ? text.shortOfGold(num::gold{price}, str::lesson{name}) :
                           price ? text.priced(num::gold{price}, str::lesson{name}) : text.freeLesson(name);
        rows.push_back({id,stamp,quote,purse<price ? 0 : score});
        offers.push_back({kind,subject,price,source});
    };
    if (magic && !e.spellbook && e.worn[17]<0)
        offer(Spellbook,0,250,b.text.school_of_wizardry.buySpellbook(),100,0);
    if (!studied && !copied) {
        const int first=magic?2:0;
        for (int stat=first;stat<first+2;++stat) {
            const int gain=primaryGain(b,stat);
            if (std::max(e.base[stat],e.power[stat])>99-gain) continue;
            const int cost=primaryCost(b,stat,e.base[stat]);
            offer(Primary,stat,cost,text.train(num::points{gain},
                str::skill{primary[stat]}),std::max(5,90-cost/100),e.base[stat]);
        }
        const int skillId=catalog&31;
        if (catalog && skillId<28) {
            const int rank=e.mastery[skillId];
            if (rank<3 && (rank>0 || e.freeSlots>0)) {
                const string title=machine(skillId) && b.has("warfare") ? text.warfare() : b.name(thingSkill,skillId);
                const string lesson=rank==0 ? text.basic(title) :
                                    rank==1 ? text.advanced(title) : text.expert(title);
                offer(Secondary,skillId,tuition,lesson,75+rank,rank);
            }
        }
        const int stock=catalog/32-1;
        if (!magic && allowedItem(e,stock) && roomInPack(e)) {
            const int price=stock>=item::axeOfSmashing ? 15000 :
                b.measure("battle_academy",Metric::Cost,e.prices[stock]);
            if (price<INT_MAX) offer(Equipment,stock,price,b.name(thingArtifact,stock),40,price);
        }
        if (magic && unsigned(stock)<70 && e.spellbook && !e.learned[stock] &&
            e.allowed[stock] && wisdom+2>=spellTier(e.day))
            offer(DailySpell,stock,b.measure("school_of_wizardry",Metric::Cost,spellPrices[stock]),
                  b.text.school_of_wizardry.learn(b.name(thingSpell,stock)),70,wisdom);
    }
    if (magic && !studied && e.spellbook && wisdom>=3) {
        // Use the first packed copy before considering worn scrolls.
        bool listed[70]{};
        auto copy=[&](int spell,int slot,int worn) {
            if (unsigned(spell)>=70 || listed[spell] || e.learned[spell] || !e.allowed[spell]) return;
            listed[spell]=true;
            offer(Copy,spell,spellPrices[spell],b.text.school_of_wizardry.copy(b.name(thingSpell,spell)),
                  95,worn ? -1-slot : 1+slot,{slot,worn});
        };
        for (int i=0;i<64;++i) {
            const auto& it=e.items[i];
            if (it.id==item::spellScroll) copy(it.scroll,i,0);
        }
        for (int i=0;i<19;++i) copy(e.wornSpells[i],i,1);
    }
    if (rows.empty()) {
        if (e.phase==2) return;
        if (studied) return refuse(r,text.dailyLimit());
        if (copied) return refuse(r,b.text.school_of_wizardry.noScrolls());
        return refuse(r,text.noLessons());
    }
    const int index=pick(e,r,1,text.chooseLesson(),rows);
    if (index<0) return;
    const auto& order=offers[index];
    if (purse<order.price) return refuse(r,text.cannotAfford());
    charge(r,order.price);
    switch (order.course) {
    case Spellbook:
        r.artifact=item::spellBook;
        next(r,2);
        return;
    case Copy:
        r.personal[1]=e.day;
        r.spell=order.id;
        r.tear=order.source;
        next(r,2);
        return;
    case Primary:
        r.power[order.id]=primaryGain(b,order.id);
        break;
    case Secondary:
        r.skill=order.id;
        r.rank=e.mastery[order.id]+1;
        break;
    case Equipment:
        r.artifact=order.id;
        break;
    case DailySpell:
        r.spell=order.id;
        break;
    }
    r.personal[0]=e.day;
    label(r.prompt,rows[index].text);
}

void study(const Book& b,const Visit& e,VisitResult& r)
{
    if (e.site==School) teach(b,e,r,b.text.school_of_wizardry);
    else teach(b,e,r,b.text.battle_academy);
}

enum Reward { Materials, Recruits, Artifact, Spell, Power, Vision, Mana, Experience };

struct Trade {
    int item;
    Reward reward;
    int id, amount;
};

constexpr Trade trades[]{
    {7,Recruits,creature::centaurCaptain,50}, {13,Recruits,creature::battleDwarf,15},
    {15,Artifact,item::targOfTheRampagingOgre,1}, {19,Materials,resource::gems,5},
    {25,Power,2,1}, {46,Materials,gold,1500}, {47,Materials,gold,1500},
    {48,Materials,gold,1500}, {49,Materials,gold,1500}, {50,Materials,gold,1500},
    {51,Materials,gold,1500}, {52,Vision,0,30}, {53,Materials,gold,1830},
    {54,Materials,gold,600}, {55,Materials,gold,2500}, {56,Materials,gold,2000},
    {58,Materials,gold,4000}, {63,Recruits,creature::royalGriffin,15},
    {66,Materials,resource::crystal,10}, {67,Materials,resource::gems,10},
    {68,Materials,resource::mercury,10}, {71,Materials,resource::wood,15},
    {72,Recruits,creature::supremeArchangel,2}, {73,Mana,0,0}, {76,Spell,54,1},
    {83,Materials,gold,2500}, {84,Materials,gold,2000}, {85,Materials,gold,500},
    {92,Experience,0,2000}, {93,Artifact,item::orbOfTheFirmament,1}, {106,Spell,17,1},
    {118,Materials,resource::ore,15}
};

string rewardName(const Book& b,const Trade& deal)
{
    const auto& text=b.text.junk_merchant;
    switch (deal.reward) {
    case Recruits: return text.troops(num::count{deal.amount}, str::troops{b.name(thingUnits,deal.id)});
    case Artifact: return b.name(thingArtifact,deal.id);
    case Spell: return text.learn(b.name(thingSpell,deal.id));
    case Power: return text.power(deal.amount);
    case Vision: return text.vision(deal.amount);
    case Mana: return text.mana(deal.amount);
    case Experience: return text.experience(deal.amount);
    default: return text.resource(num::amount{deal.amount}, str::resource{goods[deal.id]});
    }
}

bool payable(const Visit& e,const Trade& d)
{
    VisitStack check[7]{};
    switch (d.reward) {
    case Recruits: return recruit(e,check,d.id,d.amount);
    case Artifact: return allowedItem(e,d.id);
    case Spell: return e.spellbook && e.allowed[d.id] && !e.learned[d.id];
    case Power: return std::max(e.power[2],e.base[2])<99;
    case Mana: return e.mana>=0 && e.mana<SHRT_MAX;
    case Experience: return e.experience<=INT_MAX-d.amount;
    case Materials: return e.wallet.resources[d.id]<=INT_MAX-d.amount;
    case Vision: return true;
    }
    return false;
}

void barter(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.junk_merchant;
    Rows rows;
    std::vector<Trade> deals;
    const int cash=b.measure("junk_merchant",Metric::Reward,0,0,0,1);
    // Do not offer a second copy this visit. A sold item leaves a hole,
    // so the remaining duplicate slots stay identifiable across purchases.
    std::set<int> listed;
    for (int slot=0;slot<64;++slot) {
        const auto& it=e.items[slot];
        if (it.id<0 || (e.memo[slot/22]&(1<<(slot%22)))) continue;
        const Trade buyout{it.id,Materials,gold,cash};
        Trade d=buyout;
        const bool scroll=it.id==item::spellScroll;
        int key=it.id+1;
        string name;
        if (scroll) {
            if (unsigned(it.scroll)>=70) continue;
            key=200+it.scroll;
            name=text.scroll(b.name(thingSpell,it.scroll));
        } else {
            auto recipe=std::find_if(std::begin(trades),std::end(trades),[&](const Trade& row){return row.item==it.id;});
            if (recipe==std::end(trades)) continue;
            name=b.name(thingArtifact,it.id);
            d=*recipe;
        }
        if (!listed.insert(key).second) continue;
        if (!payable(e,d)) {
            d=buyout;
            if (!payable(e,d)) continue;
            key+=500;
        }
        if (d.reward==Mana) {
            d.amount=b.measure("junk_merchant",Metric::Power,0,0,0,1,SHRT_MAX-e.mana);
            // A change in the hero's remaining capacity invalidates this quote.
            key=20000+d.amount;
        }
        rows.push_back({key,slot,text.offer(str::item{name}, str::reward{rewardName(b,d)}),1});
        deals.push_back(d);
    }
    if (rows.empty()) {
        if (!e.phase) refuse(r,text.noGoods());
        return;
    }
    int index=pick(e,r,1,text.chooseTrade(),rows);
    if (index<0) return;
    const auto& d=deals[index];
    r.remove=rows[index].detail;
    for (int i=0;i<64;++i)
        if (e.items[i].id==d.item && e.items[i].scroll==e.items[r.remove].scroll)
            r.memo[i/22]|=1<<(i%22);
    switch (d.reward) {
    case Materials: r.payment.change[d.id]=d.amount; r.refreshFunds=1; break;
    case Vision: r.reveal=d.amount; break;
    case Mana: r.mana+=d.amount; break;
    case Recruits: recruit(e,r.stacks,d.id,d.amount); break;
    case Experience: r.experience=d.amount; break;
    case Artifact: r.artifact=d.id; r.stow=1; break;
    case Spell: r.spell=d.id; break;
    case Power: r.power[d.id]=d.amount; break;
    }
    next(r,2);
}

void dwelling(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.mysterious_dwelling;
    if (e.personal[0]<0) return refuse(r,text.alreadyBought());
    if (!e.personal[0]) {
        const int level=b.measure("mysterious_dwelling",Metric::Limit,0,0,e.level), age=e.day/14;
        const int best=std::clamp(std::max(level,age),0,6);
        const bool elite=(level<age ? (e.day/7)%2 : level%3)!=0;
        // The hero keeps all seven roster positions across declines,
        // retries and saves. Revealing the quote commits only this stock.
        for (int i=0;i<7;++i) {
            const int tier=b.roll(0,best);
            const int slot=tier+((tier<best || elite) && b.roll(0,1) ? 7 : 0);
            if (unsigned(e.roster[slot])>=197 || e.costs[e.roster[slot]]<0)
                return refuse(r,text.cannotSupply());
            r.personal[1+i]=1+slot;
        }
        r.personal[0]=1;
        next(r,1);
        return;
    }
    int64_t price=0;
    string list;
    bool fits=true;
    for (int i=0;i<7;++i) {
        const int slot=e.personal[1+i]-1;
        if (unsigned(slot)>=14 || unsigned(e.roster[slot])>=197 || e.costs[e.roster[slot]]<0)
            return refuse(r,text.unavailable());
        const int unit=e.roster[slot];
        // An upgraded group has one less recruit. Seven groups may merge.
        const int count=b.measure("mysterious_dwelling",Metric::Growth,0,1+slot%7,0,2,INT_MAX/7)-slot/7;
        price+=int64_t(e.costs[unit])*count;
        if (!recruit(e,r.stacks,unit,count)) fits=false;
        appendLine(list,text.group(num::count{count}, str::troops{b.name(thingUnits,unit)}));
    }
    if (price>INT_MAX) return refuse(r,text.tooCostly());
    const string quote=text.quote(str::army{list}, num::gold{int(price)});
    if (!fits) return refuse(r,text.noRoom(quote));
    if (e.wallet.resources[gold]<price) return refuse(r,text.shortOfGold(quote));
    if (e.human) {
        if (e.phase!=2) {
            r.memo[0]=int(price);
            ask(r,2,text.buy(quote));
            return;
        }
        if (e.choice!=1) { r.reply=VisitReplyCancel; return; }
        if (price!=e.memo[0]) return refuse(r,text.priceChanged());
    }
    charge(r,int(price));
    r.personal[0]=-1;
    for (int i=1;i<8;++i) r.personal[i]=0;
}

void palace(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.palace_of_dreams;
    enum { Machine=1, Ready, Spin };
    const int stake=b.measure("palace_of_dreams",Metric::Cost,0,0,0,1);
    // The automatic visit budget also includes the initial machine choice.
    const int spins=b.measure("palace_of_dreams",Metric::Limit,0,0,0,1,255);
    std::vector<int> pool;
    for (int id=7;id<=item::gateKey;++id)
        if (allowedItem(e,id) && e.rarity[id]>1) pool.push_back(id);
    if (e.phase==0 || e.phase==Machine) {
        const int entry=b.measure("palace_of_dreams",Metric::Duration,0);
        if (e.movement<entry || e.wallet.resources[gold]<stake)
            return refuse(r,text.entranceFee(num::movement{entry}, num::stake{stake}));
        Rows machines{{1,0,text.resources(),1}};
        if (!pool.empty()) machines.push_back({2,0,text.artifacts(),roomInPack(e)?2:1});
        int i=pick(e,r,Machine,text.enter(num::movement{entry}, num::stake{stake}),machines);
        if (i<0) return;
        r.movement=e.movement-entry;
        r.memo[0]=machines[i].id;
        if (!e.human) r.personal[0]=e.day;
        next(r,Ready);
        return;
    }
    const bool art=e.memo[0]==2;
    if (art && pool.empty()) return refuse(r,text.closed());
    if (e.memo[1]>=spins || e.wallet.resources[gold]<stake) return;
    if (e.human && e.phase!=Spin) {
        ask(r,Spin,text.spin(num::number{e.memo[1]+1}, num::spins{spins}, num::stake{stake})+
            (art && !roomInPack(e) ? "\n"+text.packFull() : ""));
        return;
    }
    if (e.human && e.choice!=1) return;
    const int odds=art ? std::clamp(8-int(pool.size())/100,4,8) : 15;
    int reels[3];
    for (int& v:reels) {
        if (art) {
            v=pool[b.roll(0,int(pool.size())-1)];
            if (e.rarity[v]==16 && b.roll(0,1)) v=pool[b.roll(0,int(pool.size())-1)];
        } else v=b.roll(0,e.mithril ? 7 : 6);
    }
    for (int i=0;i<3;++i)
        if (!b.roll(0,odds)) reels[i]=reels[(i+2)%3];
    charge(r,stake);
    ++r.memo[1];
    const bool win=reels[0]==reels[1] && reels[0]==reels[2];
    string receipt=text.noMatch();
    if (win) {
        const int prize=reels[0];
        if (art && roomInPack(e)) {
            r.artifact=prize;
            r.stow=1;
            receipt=text.wonArtifact(b.name(thingArtifact,prize));
        } else {
            const int resourceId=art ? int(gold) : prize;
            const int reward=art ? std::max(1000,e.prices[prize]) :
                prize==gold ? b.measure("palace_of_dreams",Metric::Reward,b.roll(0,100),e.day) :
                e.day/7+4+b.roll(0,4);
            const auto balance=int64_t(e.wallet.resources[resourceId])+r.payment.change[resourceId];
            int amount=int(std::min<int64_t>({INT_MAX,reward,INT_MAX-balance}));
            r.payment.change[resourceId]+=amount;
            receipt=text.wonResources(num::amount{amount}, str::resource{goods[resourceId]});
        }
    }
    for (int i=0;i<3;++i) r.pictures[i]=art ? Picture{8,reels[i]} : Picture{reels[i],0};
    label(r.prompt,receipt);
    if (r.memo[1]<spins && int64_t(e.wallet.resources[gold])+r.payment.change[gold]>=stake &&
        (e.human || b.roll(0,1))) next(r,Ready);
}

string findName(const Book& b,int kind,int id)
{
    const auto& text=b.text.living_skull;
    if (kind==LookupBox) return text.box();
    if (kind==LookupScroll) return text.scroll(b.name(thingSpell,id));
    return b.name(thingArtifact,id);
}

void locate(VisitResult& r,int phase,int kind,int id,int pick=0)
{
    next(r,phase,VisitFind);
    r.search=kind;
    r.target=id;
    r.pick=pick;
}

void skull(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.living_skull;
    constexpr int directionsCost=2, viewCost=1000;
    enum { Count=1, Vision, Kind, Catalog, Pay, Search, Answer, Directions, Reveal, View, Offer, Deliver };
    if (!e.human || unsigned(e.player)>=8) { r.reply=VisitReplyRefuse; return; }
    const int used=e.personal[0]==e.day ? e.personal[1] : 0;
    if (!e.phase && e.state[0]!=e.week)
        return locate(r,Count,LookupArtifact,-1);
    if (e.phase==Count && e.hits>0)
        return locate(r,Vision,LookupArtifact,-1,b.roll(0,e.hits-1));
    if (e.phase==Vision && e.found && unsigned(e.match)<171 && e.state[0]!=e.week) {
        r.state[0]=e.week;
        r.expose=b.measure("living_skull",Metric::Power,0,0,0,1,SHRT_MAX);
        r.look=2000;
        label(r.prompt,text.vision(findName(b,e.search,e.match)));
        next(r,Offer);
        return;
    }
    if (e.phase<=Pay) {
        const int searches=b.measure("living_skull",Metric::Limit,0,0,0,1);
        if (used>=searches) return refuse(r,text.noSearches());
        const int price=b.measure("living_skull",Metric::Cost,0);
        if (e.wallet.resources[gold]<price) return refuse(r,text.cost(price));
        if (e.phase<=Kind) {
            const Rows kinds{{1,0,text.artifact()},{2,0,text.spellScroll()},{3,0,text.box()}};
            const string notice=e.state[0]!=e.week ? text.noArtifact()+"\n" : "";
            int i=pick(e,r,Kind,notice+text.search(num::gold{price}, num::remaining{searches-used}),kinds);
            if (i<0) return;
            r.memo[0]=kinds[i].id-1;
        }
        const int kind=r.memo[0];
        if (e.phase!=Pay) {
            int id=-1;
            if (kind!=LookupBox) {
                Rows rows;
                const int limit=kind==LookupArtifact ? 171 : 70;
                for (int j=0;j<limit;++j) {
                    if (kind==LookupArtifact && (j==item::spellScroll || j==item::artifactLock ||
                        j==item::highlightedSlot || j>item::gateKey || e.prices[j]<0)) continue;
                    rows.push_back({j+1,kind,findName(b,kind,j)});
                }
                std::sort(rows.begin(),rows.end(),[](const Row& a,const Row& b){return a.text<b.text;});
                int i=pick(e,r,Catalog,text.whatToFind(),rows);
                if (i<0) return;
                id=rows[i].id-1;
            }
            r.memo[1]=id;
            ask(r,Pay,text.confirm(num::gold{price}, str::item{findName(b,kind,id)}));
            return;
        }
        if (e.choice!=1) { r.reply=VisitReplyCancel; return; }
        charge(r,price);
        r.personal[0]=e.day;
        r.personal[1]=used+1;
        constexpr int rates[]{resource::mercury,resource::sulfur,resource::crystal,resource::gems};
        r.memo[2]=rates[b.roll(0,3)];
        next(r,Search);
        return;
    }
    if (e.phase==Search) return locate(r,Answer,e.memo[0],e.memo[1]);
    if (!e.found) {
        label(r.prompt,text.noTreasure());
        return;
    }
    const string name=findName(b,e.search,e.match);
    if (e.phase==Answer) {
        const int fee=e.memo[2];
        ask(r,Directions,e.targetZ ? text.underground(num::amount{directionsCost},
            str::item{name}, str::resource{goods[fee]}) :
                                    text.surface(num::amount{directionsCost}, str::item{name}, str::resource{goods[fee]}));
        return;
    }
    if (e.phase==Directions) {
        if (e.choice!=1) return;
        const int fee=e.memo[2];
        if (e.wallet.resources[fee]<directionsCost) return refuse(r,text.directionsCost());
        r.requireTarget=1;
        r.payment.change[fee]=-directionsCost;
        r.refreshFunds=1;
        const int dx=e.targetX-e.x, dy=e.targetY-e.y;
        string direction;
        if (dx) direction=dx<0 ? text.west(std::abs(dx)) : text.east(dx);
        if (dy) {
            if (dx) direction+=" ";
            direction+=dy<0 ? text.north(std::abs(dy)) : text.south(dy);
        }
        if (!dx && !dy) direction=e.targetZ ? text.below() : text.above();
        label(r.prompt,text.location(str::direction{direction}, str::item{name}));
        next(r,Reveal);
        return;
    }
    if (e.phase==Reveal) {
        ask(r,View,text.reveal(num::gold{viewCost}, str::item{name}));
        return;
    }
    if (e.phase==View) {
        if (e.choice!=1) return;
        if (e.wallet.resources[gold]<viewCost) return refuse(r,text.mapCost(viewCost));
        charge(r,viewCost);
        r.expose=b.measure("living_skull",Metric::Power,0,0,0,1,SHRT_MAX);
        r.look=2000;
        next(r,Offer);
        return;
    }
    if (e.search==LookupBox) return;
    const int fee=e.search==LookupScroll ? 6 :
        allowedItem(e,e.match) && e.rarity[e.match]>=2 && e.rarity[e.match]<=8 ? 3*e.rarity[e.match] : 0;
    if (!fee || (!e.mithril && !e.wallet.resources[resource::mithril])) return;
    if (e.phase==Offer) {
        r.memo[2]=fee;
        ask(r,Deliver,text.deliver(str::item{name}, num::mithril{fee}));
    } else if (e.phase==Deliver && e.choice==1) {
        if (fee!=e.memo[2] || e.wallet.resources[resource::mithril]<fee)
            return refuse(r,text.deliveryCost());
        r.bring=fee;
        r.payment.change[resource::mithril]=-fee;
        r.refreshFunds=1;
        label(r.prompt,text.delivered(name));
    }
}

void stones(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.summoning_stones;
    if (e.state[0]==e.day) return refuse(r,text.alreadyUsed());
    if (!e.towns) return refuse(r,text.noTown());
    if (e.phase!=2) {
        const Rows options{{1,0,text.buy(),1},{2,1,text.transfer()}};
        const int chosen=pick(e,r,1,text.summon(),options);
        if (chosen<0) return;
        r.memo[1]=options[chosen].detail;
        next(r,2,VisitTown);
        return;
    }
    if (e.choice<0) { r.reply=VisitReplyCancel; return; }
    r.memo[0]=e.choice;
    r.state[0]=e.day;
    r.action=VisitOrder;
}

void townsForOrder(const Book& b,const TownList& e,TownListResult& r)
{
    if (!e.human) { r.selected=0; return; }
    const auto& text=b.text.summoning_stones;
    label(r.title,text.chooseTown());
    const int shown=std::min(e.count,11);
    for (int i=0;i<shown;++i)
        label(r.labels[i],text.town(str::faction{towns[e.towns[i]]}, str::name{e.names[i]}));
    label(r.labels[shown],text.leave());
}

void order(const Book& b,const TownOrders& e,TownOrdersResult& r)
{
    const auto& text=b.text.summoning_stones;
    bool any=false;
    for (int i=6;i>=0;--i) {
        if (e.choice>=0 && e.choice!=i) continue;
        const auto& t=e.offers[i];
        if (t.unit<0 || t.count<=0) continue;
        ResourceDelta price{};
        string quote=text.troops(num::count{t.count}, str::troops{t.name});
        bool affordable=true;
        for (int k=gold;k>=0;--k) {
            if (!t.unitCost[k]) continue;
            const int amount=t.unitCost[k]*t.count;
            price.change[k]=-amount;
            affordable&=amount<=e.wallet.resources[k];
            quote+="  "+text.price(num::amount{amount}, str::resource{goods[k]});
        }
        any=true;
        if (e.human && e.choice<0) {
            label(r.labels[i],affordable ? quote : text.unaffordable(quote));
            continue;
        }
        if (!affordable) continue;
        r.payment=price;
        r.selected=i;
        return;
    }
    if (!any) label(r.message,text.unavailable());
    else if (e.choice>=0) label(r.message,text.cannotAfford());
    else if (e.human) {
        label(r.title,e.garrison ? text.transferFrom(e.town) : text.recruitFrom(e.town));
        label(r.labels[7],text.leave());
    }
}

void portal(const Book&,const Visit&,VisitResult& r)
{
    r.action=VisitPortal;
}

// Each column is a faction at one tier. Neutral creatures share the
// neutral column's probability even where several alternatives exist.
using Destinations=std::array<std::vector<int>,10>;

Destinations transformations(const Book& b,const Visit& e,const TroopSlot& t)
{
    Destinations result;
    const int unit=t.unit;
    if (unsigned(unit)>=197 || !t.count || unsigned(t.level)>7 ||
        (unit>=creature::catapult && unit<=creature::arrowTowers) ||
        (unit>=creature::ghost && unit<=creature::emissaryOfLore) ||
        (unit>=creature::paladinA && unit<=creature::astralSpiritD) ||
        (e.expanded && e.fight[unit]>e.fight[creature::darknessDragon])) return result;
    const int tier=t.level>=6 && e.expanded && e.fight[unit]>=e.fight[creature::bloodDragon] ? 7 : t.level;
    auto add=[&](int town,int id) {
        if (unsigned(id)<197 && e.costs[id]>=0 && e.health[id]>0) result[town].push_back(id);
    };
    for (int town=0;town<9;++town) {
        if (tier==7) add(town,creature::supremeArchangel+town);
        else if (tier==6 && town==1 && b.has("rampart_dragons")) add(town,creature::greenDragon);
        else add(town,e.basic[7*town+tier]);
    }
    switch (tier) {
    case 0: add(9,creature::halfling); break;
    case 1: add(9,creature::rogue); break;
    case 2: add(9,creature::mummy); break;
    case 3: add(9,creature::sharpshooter); break;
    case 4:
        add(9,creature::arcticSharpshooter);
        add(9,creature::lavaSharpshooter);
        add(9,creature::goldGolem);
        break;
    case 5:
        add(9,creature::enchanter);
        add(9,creature::sorceress);
        add(9,creature::diamondGolem);
        break;
    case 6: add(9,e.expanded ? creature::gorynych : creature::faerieDragon); break;
    case 7: add(9,creature::faerieDragon); break;
    }
    return result;
}

int factions(const Destinations& targets)
{
    return int(std::count_if(targets.begin(),targets.end(),[](const auto& v){ return !v.empty(); }));
}

int transform(const Book& b,const Destinations& targets,int chosen,int chance)
{
    const int count=factions(targets);
    // Six tickets divide evenly among columns of one, two or three units.
    // On a miss only the other columns participate.
    int roll=b.roll(0,6*(chance ? 100*(count-1) : count)-1);
    for (int town=0;town<10;++town) {
        const auto& options=targets[town];
        if (options.empty()) continue;
        const int tickets=6*(!chance ? 1 : town==chosen ? chance*(count-1) : 100-chance);
        if (roll<tickets) return options[roll%options.size()];
        roll-=tickets;
    }
    throw std::logic_error("incomplete transformation table");
}

void altar(const Book& b,const Visit& e,VisitResult& r)
{
    const auto& text=b.text.transformation_altar;
    enum { Investment=1, Faction };
    if (e.state[0]==e.week) return refuse(r,text.closed());
    std::array<Destinations,7> choices;
    int ready=0;
    for (int i=0;i<7;++i) {
        choices[i]=transformations(b,e,e.troops[i]);
        if (factions(choices[i])>=2) ++ready;
    }
    if (!ready) return refuse(r,text.noTroops());
    const int limit=b.measure("transformation_altar",Metric::Limit,0,0,0,1,100);
    const int available=std::clamp(e.mana,0,limit);
    int chance=e.memo[0], chosen=-1;
    if (e.phase!=Faction) {
        Rows rows;
        for (int rate:{100,75,66,50,33,25,10,0}) {
            int cost=available*rate/100;
            if (!rows.empty() && rows.back().detail==cost) continue;
            const string offer=cost ? text.invest(cost) : text.randomFactions();
            const int score=!cost ? 1 : cost>=25 && cost<=e.mana*3/4 ? cost : 0;
            rows.push_back({cost+1,cost,offer,score});
        }
        int i=pick(e,r,Investment,text.transform(ready),rows);
        if (i<0) return;
        chance=r.memo[0]=rows[i].detail;
    }
    if (chance<0 || chance>available) return refuse(r,text.noMana());
    auto skip=[&](int i,int faction) {
        int current=e.troops[i].faction;
        return factions(choices[i])<2 || (faction>=0 && (current<0 ? 9 : current)==faction);
    };
    if (chance) {
        Rows rows;
        for (int town=0;town<10;++town) {
            int count=0;
            for (int i=0;i<7;++i) {
                if (skip(i,town)) continue;
                if (choices[i][town].empty()) { count=0; break; }
                ++count;
            }
            if (count) rows.push_back({town+1,count,text.faction(num::count{count}, str::faction{towns[town]}),
                                       town==e.town ? 20 : count});
        }
        int i=pick(e,r,Faction,text.chooseFaction(),rows);
        if (i<0) return;
        chosen=rows[i].id-1;
    }
    int changed=0;
    for (int i=0;i<7;++i) {
        if (skip(i,chosen)) continue;
        const int unit=transform(b,choices[i],chosen,chance);
        if (unit==e.troops[i].unit) continue;
        r.stacks[i]={VisitUnitRetrain,unit,e.troops[i].count};
        ++changed;
    }
    r.mana-=chance;
    r.state[0]=e.week;
    r.closed=1;
    label(r.prompt,text.result(changed));
    label(r.sound,"TELPTOUT.wav");
}

int lessonValue(const Book& b,const AdventureOffer& e,int stat)
{
    const int funds=e.visit.wallet.resources[gold];
    int fee=INT_MAX;
    for (int i=stat;i<=stat+1;++i)
        if (e.primary[i]<=99-primaryGain(b,i)) fee=std::min(fee,primaryCost(b,i,e.primary[i]));
    if (e.lesson.kind==SubjectSecondary && e.lesson.mastery<3 && (e.lesson.mastery || !e.lesson.full))
        fee=std::min(fee,tuition);
    if (fee==INT_MAX || fee>funds) return 0;
    int64_t value=int64_t(e.experienceIncrement)*e.experienceValue-int64_t(fee)*e.goldValue;
    return int(std::clamp<int64_t>(value/10000,0,INT_MAX/100));
}

template<Site S> void inspect(const Book& b,const AdventureQuery& e,AdventureQueryResult& r)
{
    const auto& view=e.landmark;
    if (!isSite<S>(view.site)) return;
    const auto& a=e.offer;
    const auto& v=a.visit;
    const int coins=v.wallet.resources[gold];
    const int record=view.personal[0];
    string status;
    int value=0;
    switch (view.site) {
    case Dwelling:
        if (record<0) status=b.text.mysterious_dwelling.purchased();
        else if (coins>0) value=1500;
        break;
    case Alms:
        if (record) status=b.text.alms_house.served();
        else {
            if (v.level<=1) value=500;
            for (int i=0;i<7;++i)
                if (!v.wallet.resources[i]) value+=50;
            for (int i=0;i<4;++i)
                if (a.primary[i]==floorFor(i)) value+=300;
        }
        break;
    case Altar:
    case Tower:
        if (view.state[0]==view.week)
            status=view.site==Altar ? b.text.transformation_altar.visited() : b.text.arcane_tower.visited();
        else if (view.site==Altar) value=400;
        else {
            for (int gain=0;gain<4;++gain)
                for (int loss=0;loss<4;++loss)
                    if (a.primary[gain]<99 && a.primary[loss]-a.primary[gain]>=2) value=500;
        }
        break;
    case Stones:
        if (view.state[0]==view.day) status=b.text.summoning_stones.visited();
        else value=1000;
        break;
    case Academy:
    case School:
        if (record==view.day)
            status=view.site==School ? b.text.school_of_wizardry.lessonTaken() : b.text.battle_academy.lessonTaken();
        else if (view.site==School && view.personal[1]==view.day) status=b.text.school_of_wizardry.copying();
        else value=lessonValue(b,a,view.site==Academy ? 0 : 2);
        break;
    case Mirror:
        value=450;
        break;
    case Merchant:
        if (e.artifacts>0) value=250;
        break;
    case Palace:
        if (record!=view.day && coins>=5000 && coins>=b.measure("palace_of_dreams",Metric::Cost,0,0,0,1))
            value=100;
        break;
    case Skull:
        if (view.state[0]!=view.week) status=b.text.living_skull.freeVision();
        break;
    case Air: case Fire: case Water: case Earth:
        if (record>view.day) status=b.text.magic_mushrooms.active();
        else if (a.book) value=800;
        break;
    default:
        break;
    }
    if (e.purpose==QueryPurposeValue) {
        r.value=value;
        r.handled=1;
    } else if (e.purpose==QueryPurposeHint || e.purpose==QueryPurposePopup) {
        const auto site=describeSite(b,view.site);
        label(r.hint,site.name+"\n\n"+(status.empty() ? site.hint : status));
        r.handled=1;
    }
}

using Operation=void (*)(const Book&,const Visit&,VisitResult&);
template<Site S,Operation service> void visit(const Book& b,const Visit& e,VisitResult& r)
{
    if (!isSite<S>(e.site)) return;
    r.reply=VisitReplyClaim;
    r.seen=1;
    service(b,e,r);
}
}

void landmarks(Book& b)
{
    b.system("alms_house",describe<Alms>,inspect<Alms>,visit<Alms,charity>);
    b.metrics("alms_house",{Metric::Limit,Metric::Power,Metric::Reward});
    b.system("arcane_tower",describe<Tower>,inspect<Tower>,visit<Tower,exchange>);
    b.metrics("arcane_tower",{Metric::Limit});
    b.system("battle_academy",describe<Academy>,inspect<Academy>,visit<Academy,study>,lessons<Academy>);
    b.metrics("battle_academy",{Metric::Cost,Metric::Power});
    b.system("junk_merchant",describe<Merchant>,inspect<Merchant>,visit<Merchant,barter>);
    b.metrics("junk_merchant",{Metric::Reward,Metric::Power});
    b.system("living_skull",describe<Skull>,inspect<Skull>,visit<Skull,skull>);
    b.metrics("living_skull",{Metric::Cost,Metric::Limit,Metric::Power});
    b.system("magic_mushrooms",describe<Air>,inspect<Air>,visit<Air,mushroom>);
    b.system("market_of_time",describe<Market>,inspect<Market>,visit<Market,forget>,marketSites,marketPlacement);
    b.metrics("market_of_time",{Metric::Cost,Metric::Duration});
    b.system("mirror",describe<Mirror>,inspect<Mirror>,visit<Mirror,portal>);
    b.system("mysterious_dwelling",describe<Dwelling>,inspect<Dwelling>,visit<Dwelling,dwelling>);
    b.metrics("mysterious_dwelling",{Metric::Limit,Metric::Growth});
    b.system("palace_of_dreams",describe<Palace>,inspect<Palace>,visit<Palace,palace>);
    b.metrics("palace_of_dreams",{Metric::Duration,Metric::Cost,Metric::Limit,Metric::Reward});
    b.system("school_of_wizardry",describe<School>,inspect<School>,visit<School,study>,lessons<School>);
    b.metrics("school_of_wizardry",{Metric::Cost,Metric::Power});
    b.system("summoning_stones",describe<Stones>,inspect<Stones>,visit<Stones,stones>,townsForOrder,order);
    b.system("transformation_altar",describe<Altar>,inspect<Altar>,visit<Altar,altar>);
    b.metrics("transformation_altar",{Metric::Limit});
}
}
