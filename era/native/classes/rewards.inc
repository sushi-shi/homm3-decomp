namespace award {
enum Kind { none, offer, recover, restore, mana, goods, join, experience, artifact, spell, primary };
enum Next { stop, attacker, defender, creatures, spells, equipment };
}

void attract(const Book& b,const BattleReward& e,FieldAward& r)
{
    const auto& h=e.recipient;
    if (!h.leader.career.skills[4]) return;
    Terms terms=appeal(h.leader);
    if (!chance(b,terms.probability)) return;
    int eligible[7]={};
    for (int i=0;i<7;++i) eligible[i]=h.troops[i].unit>=0 && h.crowd[i] && h.troops[i].count>=2;
    int i=weighted(b,eligible,7);
    if (i<0) return;
    const auto& t=h.troops[i];
    int n=std::clamp(percent(t.count,2+b.roll(0,terms.extra)),1,1000);
    if (t.level<=4 && n<=1) n=b.roll(2,4);
    if (t.level<=3 && n<=2) n=b.roll(3,6);
    if (t.level<=1 && n<=5) n=b.roll(5,10);
    if (n>INT_MAX-t.count) return;
    int material=0;
    auto costs=h.materials[i].units;
    for (int j=0;j<6;++j) if (costs[j]) material=j;
    int64_t units=int64_t(costs[material])*n*terms.rate/100;
    int64_t gold=int64_t(t.price)*n*(enabled(b,ClassicDiplomacy)?250:200)/100*terms.rate/100;
    if (units<0 || units>INT_MAX || gold>INT_MAX) return;
    r.kind=award::offer; r.recruit=i; r.count=n;
    r.cost[6]=std::max(1,int(gold)); r.cost[material]=int(units);
    r.denied=r.cost[6]>e.wallet.resources[6] || units>e.wallet.resources[material];
    if (r.denied) r.compensation=1500;
    constexpr const char* names[]={"wood","mercury","ore","sulfur","crystal","gems"};
    const auto& text=b.text.advanced_classes.adventure;
    const num::count count{n};
    const str::troops troops{h.names[i]};
    const num::gold price{r.cost[6]};
    if (units) label(r.offer,text.hireWithSupplies(count,troops,price,
        num::amount{units},str::resource{names[material]}));
    else label(r.offer,text.hireForGold(count,troops,price));
    label(r.insult,text.recruitsGift());
}

int relief(const Adventurer& h,const Engineering& plan,int rank,int base)
{
    int factor=1+rank+!!h.worn[5]+(h.specialty==27);
    int n=percent((base+2*h.level)*factor,output(h,plan).efficiency);
    return plan.levels[7]==3?2*n:n;
}

void rescue(const Book& b,const BattleRecipient& e,FieldAward& r)
{
    const auto& h=e.leader;
    int rank=h.career.skills[27];
    int tent=h.worn[6] && rank?1+(h.specialty==27 && h.level>=20):0;
    int healed[7]={};
    for (int i=0;i<tent+(h.career.path==Druid);++i) {
        int pool=relief(h,e.plan,i<tent?rank:std::max(rank,3),b.roll(5,40));
        int first=b.roll(0,6);
        for (int j=0;j<7;++j) {
            int slot=(first+j)%7, lost=e.lost[slot]-healed[slot], hp=e.vitality[slot];
            if (lost<=0 || hp<=0 || hp>pool || e.troops[slot].count<=0) continue;
            int n=std::min(lost,pool/hp);
            healed[slot]+=n;
            r.kind=award::recover; r.slot[i]=slot; r.healed[i]=n;
            const auto& text=b.text.advanced_classes.adventure;
            const str::hero hero{e.name};
            const num::count count{n};
            const str::troops troops{e.names[slot]};
            label(r.notes[i],i<tent ? text.firstAidRescue(hero,count,troops) : text.druidRescue(hero,count,troops));
            break;
        }
    }
}

void estates(const Book& b,const BattleRecipient& e,FieldAward& r)
{
    int rank=e.leader.career.skills[13];
    if (!rank) return;
    int good=b.roll(0,9);
    if (good>=8) return;
    if (good==7) good=6;
    if (e.mithril && chance(b,4)) good=7;
    int bonus=e.leader.level/10+std::max(0,rank-2);
    r.amount=1;
    if (good==6) {
        r.credit=1;
        r.amount=bonus*250+b.roll(0,rank==1?300:rank==2?400:250);
    } else if (good<6) r.amount=bonus+(rank==1?1:b.roll(rank==2?1:0,2));
    r.kind=award::goods; r.item=good; r.show=e.atTurn?1:0;
    label(r.text,b.text.advanced_classes.adventure.estates(e.name));
}

void repair(const BattleReward& e,BattleRewardResult& out)
{
    const auto& h=e.recipient;
    auto old=h.side?e.right:e.left;
    auto edits=h.side?out.right:out.left;
    if (!old[cell::machineHero]) return;
    edits[cell::machineHero]=edits[cell::equipment]={1,0};
    int rank=h.plan.levels[10];
    if (h.id<0 || old[cell::machineHero]!=h.id+1 || !rank) return;
    auto& r=out.field;
    for (int i=0;i<3;++i)
        if ((old[cell::equipment]&(1<<i)) && h.vacant[i] && !h.leader.worn[4+i]) {
            r.kind=award::restore; r.restore|=1<<i; ++r.service;
            if (rank==1 && e.human) r.time+=300;
        }
    r.time=std::min(r.time,h.movement);
    r.service=std::min(r.service,1000-h.plan.maintained);
}

void goblinFind(const Book& b,const BattleReward& e,BattleRewardResult& out)
{
    const auto& h=e.recipient;
    int grade=h.plan.levels[4];
    if (!grade || !h.leader.human) return;
    auto& r=out.field;
    if (e.request==1) {
        int id=weighted(b,h.strays,197);
        if (grade==3 || chance(b,grade==2?44:33)) {
            id=h.leader.profession/2*14+b.roll(0,13);
            if (id==122 || id==124) id=127;
            for (int i=0;i<2;++i) {
                const auto& t=h.troops[b.roll(0,6)];
                if (t.unit>=0 && t.count>0) {id=t.unit; break;}
            }
        }
        if (h.id==48 && chance(b,67)) id=b.roll(46,47);
        if (h.id==109 && chance(b,67)) id=b.roll(84,97);
        if (id<0 || id>=197) return;
        int tier=h.tier[id];
        r.amount=std::max(1,h.growth[id]+b.roll(0,2));
        if (h.day<22 && id>=132 && id<=135) id=138;
        if (tier==6 && h.day<16) id=137;
        if (tier==5 && h.day<8) id=138;
        r.kind=award::join; r.item=id;
    } else if (e.request==2) {
        int eligible[70]={};
        for (int i=0;i<70;++i)
            eligible[i]=h.spells[i]>=(grade==3?3:1) && h.spells[i]<=std::min(grade==3?5:4,2+h.wisdom);
        int id=weighted(b,eligible,70);
        if (id<0 || !h.leader.worn[0]) return;
        r.kind=award::spell; r.item=id;
    } else if (e.request==3) {
        r.kind=award::artifact;
        int n=b.roll(0,5);
        if ((grade==2 && n==3) || (grade>=2 && n==4)) r.quality=8;
        else if (grade>=2 && n==5) r.quality=16;
    } else {
        if (!chance(b,gradeValue(grade,15,20,35))) return;
        int pick=b.roll(0,grade==1?15:16);
        bool late=h.day>170;
        int level=h.leader.level;
        if (pick<=3) {
            r.kind=award::goods; r.item=6; r.credit=3;
            r.amount=b.roll(1,level+1)*300+200+b.roll(0,5000)+(late?2000:0)+gradeValue(grade,0,2000,5000);
        } else if (pick<=7) {
            r.kind=award::goods; r.item=b.roll(0,5);
            int n=b.roll(1,13)+(late?2:0)+gradeValue(grade,0,2,5);
            r.amount=oneOf(r.item,{0,2})?n*3/2:n;
        } else if (pick<=10) { out.next=award::creatures; return; }
        else if (pick<=13) {
            r.kind=award::experience;
            r.amount=level*150+b.roll(0,1000)+(late?b.roll(0,2000):0)+gradeValue(grade,0,10000,20000);
            for (int threshold:{15,20,40,50}) if (level>threshold) r.amount*=2;
        } else if (pick==14) {
            out.next=award::equipment; r.quality=b.roll(0,2)==2?4:2;
            return;
        } else if (pick==15) {
            if (h.leader.worn[0]) out.next=award::spells;
            return;
        } else {
            r.kind=award::primary; r.item=b.roll(0,3); r.amount=1;
        }
    }
    r.show=3;
    label(r.hint,b.text.advanced_classes.adventure.goblinSupport());
    label(r.text,b.text.advanced_classes.adventure.goblinDiscovery());
}

void reward(const Book& b,const BattleReward& e,BattleRewardResult& out)
{
    const auto& h=e.recipient;
    bool active=h.id>=0 && h.owner>=0;
    auto& r=out.field;
    if (e.stage==1) {
        if (e.step==0) {
            if (active && h.atTurn) attract(b,e,r);
            if (e.human) out.next=award::attacker;
        } else if (e.step==1) {
            if (h.retained) estates(b,h,r);
            out.next=award::attacker;
        } else if (e.step<=3) {
            if (active) rescue(b,h,r);
            out.next=e.step==2?award::defender:award::attacker;
        } else {
            int rank=h.plan.levels[8];
            if (active && h.retained && h.seated && rank && h.leader.worn[6] && h.healed>0) {
                r.kind=award::goods; r.item=6; r.credit=2; r.show=2;
                r.amount=amount(int64_t(h.healed)*gradeValue(rank,1,3,5));
                label(r.text,b.text.advanced_classes.adventure.treatmentEarnings());
            }
            if (e.step==4) out.next=award::defender;
        }
    } else if (e.stage==2 && h.retained) {
        r.kind=award::mana;
        r.mana=h.mana+refill(h.leader,h.plan,h.mana,h.maximum);
    } else if (e.stage==3) {
        if (e.step<2) {
            repair(e,out);
            if (!e.step) out.next=award::defender;
            else if (e.human && e.interactive) out.next=award::attacker;
        } else if (e.human && e.interactive && h.retained) goblinFind(b,e,out);
    }
}
