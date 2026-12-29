enum ObjectType {
    ArenaSite=4, ArtifactSite=5, PandoraSite=6, CampfireSite=12, BankSite=16, TowerSite=23, EventSite=26,
    GardenSite=32, LibrarySite=41, SchoolMagicSite=47, CampSite=51, MineSite=53, MonsterSite=54,
    ObeliskSite=57, AxisSite=61, PileSite=79, ScholarSite=81, SeerSite=83, TownSite=98,
    ChestSite=101, UniversitySite=104, SchoolWarSite=107, WitchSite=113
};

void enter(const Book&, const AdventureEnter& e,AdventureEnterResult& r)
{
    if (!e.classes) return;
    if (e.visit.human && e.visit.object==ObeliskSite) r.task=EntryTaskClue;
    if (e.visit.object==ChestSite && e.visit.subtype==7) r.task=EntryTaskOpal;
}

void visited(const Book& b,const AdventureEnd& e,AdventureEndResult& r)
{
    if (!e.classes || !e.arrived) return;
    int site=e.visit.object;
    if (e.market || (e.visit.human && (oneOf(site,{PandoraSite,EventSite,ScholarSite,SeerSite,UniversitySite,WitchSite}) ||
        (site==TownSite && e.town==8)))) r.task=VisitTaskReview;
    if (!e.learning || e.progress.flags==e.progress.previousFlags) return;
    static constexpr int odds[]={0,25,28,33,35,40};
    int first,last;
    switch (site) {
    case ArenaSite: case SchoolWarSite: first=0; last=1; break;
    case SchoolMagicSite: first=2; last=3; break;
    case TowerSite: first=last=1; break;
    case GardenSite: first=last=3; break;
    case CampSite: first=last=0; break;
    case AxisSite: first=last=2; break;
    case LibrarySite: first=0; last=3; break;
    default: return;
    }
    if (!chance(b,odds[e.learning]+15*(e.specialty==skill::learning))) return;
    const int stat=b.roll(first,last);
    if (!e.room[stat]) return;
    r.change.primary[stat]=1;
    r.picture.kind=31+stat;
    r.picture.id=1;
    label(r.text,b.text.advanced_classes.adventure.extraLesson(e.name));
}

bool vestments(const Adventurer& h) { return sets[Diplomats].count(h.worn)==3; }

void quote(const Book& b,const AdventureQuote& e,AdventureQuoteResult& r)
{
    if (!e.classes) return;
    const auto& h=e.leader;
    const auto& g=e.goods;
    const int n=h.career.skills[skill::navigation];
    if (g.kind==GoodsChest && n>0)
        r.increase=1+(n>=3)+(n>=5)+h.worn[67]+vestments(h);
    const int site=e.visit.object;
    if (h.career.level>=4 && (h.career.path==Explorer || h.career.path==Hunter) &&
        ((site==MonsterSite && h.career.level==5) || (site==ChestSite && e.visit.subtype==0) ||
         oneOf(site,{ArtifactSite,CampfireSite,BankSite,MineSite,PileSite}))) {
        if (chance(b,50)) {
            const int cost=std::max(0,g.saved-g.movement);
            r.refund=std::max(0,(cost<150 ? cost : cost-cost/2)-g.refund);
        } else if (g.kind==GoodsBank) r.increase=1000*b.roll(1,e.month+1);
        else if (g.kind==GoodsChest) r.increase+=b.roll(1,3);
        else if (g.kind==GoodsPile || g.kind==GoodsFire) r.increase=b.roll(0,e.month);
    }
    r.increase=std::min(r.increase,g.limit-g.quantity);
    if (g.kind==GoodsChest && r.increase)
        label(r.prompt,b.text.advanced_classes.adventure.extraGold(r.increase*g.unit));
}

void nobility(const Book& b,const Nobility& e,NobilityResult& r)
{
    static constexpr int growth[][7]={
        {6,4,3,2,1,0,0},{9,5,4,3,2,1,0},{14,6,5,4,3,2,1},{20,10,6,5,4,3,1},{25,15,10,8,6,4,2},
        {40,30,25,20,15,10,2},{80,40,35,30,25,15,4}
    };
    const auto& h=e.leader;
    int row=h.career.skills[skill::navigation]-1;
    if (e.occasion==2) {
        if (h.career.path!=Explorer || h.career.level<4) return;
        row=5+(h.career.level==5);
        r.gold=row==6?15000:8000;
        label(r.text,b.text.advanced_classes.adventure.drawRecruits(str::hero{e.name},num::gold{r.gold}));
    } else if (row<0) return;
    else if (!e.occasion) label(r.text,b.text.advanced_classes.adventure.inviteRecruits(e.name));
    for (int i=0;i<7;++i) {
        if (e.units[i]<0) continue;
        int n=growth[row][i];
        if (e.occasion!=2) {
            if (h.specialty==skill::navigation) n=percent(n,100+3*h.level);
            if (h.worn[68]) n+=6-i+(vestments(h)?std::max(1,6-i):0);
        }
        r.bonus[i]=n;
    }
}

struct Terms {
    int probability, extra, rate;
    int gold(int base,bool classic) const
    {
        return amount(int64_t(base)*(classic?250:200)*rate/10000);
    }
};

Terms appeal(const Adventurer& h)
{
    Terms t{rankValue(skill::diplomacy,h.career.skills[skill::diplomacy]),4,100};
    const int multiplier=1+vestments(h);
    if (h.worn[66]) t.rate-=multiplier*15;
    if (h.worn[67]) t.probability+=multiplier*10;
    if (h.worn[68]) t.extra+=multiplier*2;
    if (h.specialty==skill::diplomacy) {
        t.probability+=1+h.level/4;
        t.extra+=1+h.level/10;
        t.rate-=1+h.level/2;
    }
    t.probability=std::min(t.probability,100);
    t.rate=std::max(1,t.rate);
    return t;
}

void timeMarket(const Book& b,const TimeMarket& e,TimeMarketResult& r)
{
    const auto& text=b.text.advanced_classes.adventure;
    constexpr int fee=1000;
    label(r.accept,"Continue");
    label(r.cancel,"Stop");
    if (e.phase==0) {
        label(r.text,text.marketWelcome(fee));
    } else if (e.phase==1) {
        label(r.text,text.marketChoose());
    } else if (e.phase==3) {
        label(r.text,text.marketForgotten(lessonName(b,e.skill)));
        label(r.accept,"Done");
    } else {
        const str::rank rank{rankName[e.rank]};
        const str::skill skill{lessonName(b,e.skill)};
        const num::gold gold{fee};
        if (e.gold<fee) {
            label(r.text,text.marketPoor(rank,skill,gold));
            return;
        }
        r.go=1;
        if (e.count>=2) {
            r.cost=fee;
            r.lower=b.roll(1,3)==1;
        }
        if (r.lower && e.rank==1) {
            label(r.text,text.marketLastRank(rank,skill));
            label(r.accept,"Done");
        } else {
            if (e.count<2) label(r.text,text.marketOffer(rank,skill,gold));
            else if (r.lower) label(r.text,text.marketLowered(rank,skill,gold));
            else label(r.text,text.marketUnchanged(rank,skill,gold));
            label(r.accept,text.marketPay(fee));
        }
    }
}

void morning(const Book& b,const CareerDay& e,CareerDayResult& r)
{
    const auto& h=e.leader;
    switch (e.phase) {
    case 0: {
        if (h.career.path!=Explorer || h.career.level!=5) return;
        static constexpr int limits[][7]={
            {25,15,10,8,6,4,1},{30,20,14,11,8,6,1},{40,25,18,14,10,8,2},
            {50,30,21,17,12,10,2},{60,35,25,20,15,12,3},{70,40,30,25,20,15,4}
        };
        int n=sets[Traveler].count(h.worn)==3 ? std::min(5,h.victories[2]/20) : 0;
        for (int i=0;i<7;++i) {
            const auto& group=e.troops[i];
            if (group.unit<0 || unsigned(group.level)>=7) continue;
            r.extra[i]=std::min(b.measure("advanced_classes",Metric::Growth,group.count,n),limits[n][group.level]);
            r.gathered[group.level]+=r.extra[i];
        }
        break;
    }
    case 1:
        if (h.hero==130 && h.level>=5) {
            r.unit=creature::firebird;
            r.recruits=1;
        }
        break;
    case 2:
        if (oneOf(h.hero,{15,18,47,52,79,94,143}))
            r.goods[b.roll(0,5)]=h.hero==94 ? h.level/10+1 : 1;
        break;
    case 3:
        if (h.worn[item::statueOfLegion])
            for (int i=0;i<7;++i)
                if (e.troops[i].living) r.extra[i]=percent(e.troops[i].count,3);
        break;
    case 4:
        if (!h.worn[item::pendantOfTotalRecall]) return;
        r.experience=1000;
        r.picture=17;
        r.item=1000;
        label(r.text,b.text.advanced_classes.adventure.recall(e.name));
        break;
    case 5: {
        static constexpr int kind[]={4,5,1,2,3,0,6,6,6};
        static constexpr int amount[]={1,1,1,2,1,2,1000,750,500};
        for (int i=0;i<9;++i) {
            const auto& s=e.supplies[i];
            if (!b.has("backpack")) r.goods[kind[i]]+=std::max(0,s.total-s.worn)*amount[i];
            if (i==3 || i==5) r.goods[kind[i]]+=s.worn;
        }
        if (!b.has("backpack")) for (int i:{4,5,1,3}) r.goods[i]+=5*std::max(0,e.supplies[9].total-e.supplies[9].worn);
        break;
    }
    case 6: {
        if (!h.worn[item::glyphOfGallantry]) return;
        int pool[7]={};
        for (int i=0;i<7;++i)
            pool[i]=e.troops[i].count>0 && unsigned(e.troops[i].level)<6;
        int i=weighted(b,pool,7);
        if (i<0) return;
        static constexpr int base[]={10,7,5,3,2,1}, extra[]={13,10,8,6,4,2};
        int tier=e.troops[i].level;
        r.extra[i]=base[tier]+b.roll(0,extra[tier]);
        label(r.text,b.text.advanced_classes.adventure.followers(str::hero{e.name},
            num::count{r.extra[i]},str::troops{e.names[i]}));
        break;
    }
    }
}

void prize(const Book& b,const BattlePrize& e,BattlePrizeResult& r)
{
    const auto& h=e.leader;
    const auto& text=b.text.advanced_classes.adventure;
    switch (e.phase) {
    case 0: {
        if (!h.worn[item::cornucopia]) return;
        int n=h.level/10+1;
        r.resource=r.picture=b.roll(0,6);
        r.amount=r.item=r.resource<6 ? n+b.roll(0,3) : n*500+1000+b.roll(0,1500);
        label(r.text,text.cornucopia(e.name));
        break;
    }
    case 1:
        if (sets[Tomes].count(h.worn)!=4) return;
        r.item=r.experience=1000+5*(std::min(e.experience,15000000)/500);
        r.picture=17;
        label(r.text,text.elementalTomes());
        break;
    case 2:
        if (sets[Battle].count(h.worn)!=5 || !chance(b,30)) return;
        r.stat=b.roll(0,3);
        r.picture=31+r.stat;
        r.item=1;
        label(r.text,text.battleSet());
        break;
    case 3:
        if (h.level<20 || !h.human) return;
        for (int i=0;i<3;++i) {
            const bool own=h.career.path==(1<<i) && h.career.level>=4;
            if (!own && sets[Fortune].count(h.worn)<4) continue;
            for (int id:regalia[i]) {
                if (e.claimed&(1<<(id-161))) continue;
                if (!chance(b,2+(own && h.career.level==5)+h.worn[47])) break;
                r.relic=r.item=id;
                r.picture=8;
                label(r.text,text.regalia(pathName[1<<i]));
                return;
            }
        }
        break;
    case 4:
        if (!h.worn[item::statesmansMedal]) return;
        r.resource=6;
        r.amount=(1000+200*h.level)*(1+vestments(h));
        label(r.text,text.medal(r.amount));
        break;
    case 5:
        if (!h.worn[item::bootsOfPolarity] || !chance(b,25)) return;
        r.movement=250;
        label(r.text,text.boots(r.movement));
        break;
    }
}

// Scouting samples eligible creatures once. Terrain and party gates run
// before the discovery roll, and the encounter request carries no fake army.
void scout(const Book& b,const ScoutStep& e,ScoutStepResult& r)
{
    const auto& text=b.text.advanced_classes.adventure;
    if (e.part==3) {
        r.prize=b.roll(0,4);
        if (r.prize) label(r.victory,text.patrolLesson(e.name));
        return;
    }
    if (e.part) {
        const str::hero hero{e.name};
        const num::count count{e.count};
        const str::troops troops{e.count==1?e.singular:e.plural};
        label(r.text,e.part==1 ? text.scoutAllies(hero,count,troops) : text.scoutPatrol(hero,count,troops));
        return;
    }
    const bool set=sets[Traveler].count(e.worn)>=2;
    int rank=std::max(e.rank,int(set || e.pendant));
    if (!rank) return;
    static constexpr int threshold[]={0,925,875,825,725,650};
    if (e.human) r.sight=5+rank;
    r.limit=std::max(100,threshold[rank]-e.specialty*(75+4*e.level)-100*set-75*e.pendant);
    if (!e.open) return;
    int n=b.roll(0,r.limit);
    if (!n || n>18) return;
    if (n==18 && e.lenses<b.roll(1,4)) return;
    if ((n==15 || n==16) && chance(b,50)) n=5;
    const int own=e.specialty;
    switch (n) {
    case 1:
        r.item=r.mana=b.roll(10,20)+own*5;
        r.picture=35;
        label(r.text,text.scoutSpring(e.name));
        break;
    case 2:
        r.item=r.gold=b.roll(1,e.level+1)*200+500+b.roll(0,1000)+1000*own;
        r.picture=6;
        label(r.text,text.scoutGold(e.name));
        break;
    case 3: case 4:
        r.resource=r.picture=b.roll(0,5);
        r.quantity=(n==3?b.roll(1,4):b.roll(3,8))+2*own;
        if (r.resource==0 || r.resource==2) r.quantity=r.quantity*3/2;
        r.item=r.quantity;
        label(r.text,text.scoutSupplies(e.name));
        break;
    case 5: case 17: {
        int troop=-1;
        if (e.hero==48 && b.roll(1,3)<3) troop=b.roll(46,47);
        else if (e.hero==109 && b.roll(1,3)<3) troop=b.roll(84,97);
        else if (!e.human || b.roll(1,3)==1) {
            int pool[7]={};
            for (int i=0;i<7;++i) pool[i]=e.troops[i]>=0;
            int slot=weighted(b,pool,7);
            troop=slot>=0 ? e.troops[slot] : e.profession/2*14+b.roll(0,13);
            if (troop==122 || troop==124) troop=127;
        }
        if (troop<0) troop=weighted(b,e.strays,197);
        if (troop<0) return;
        r.event=1;
        r.unit=troop;
        r.amount=b.roll(0,2);
        return;
    }
    case 6: case 7:
        r.morale=n==6;
        r.luck=n==7;
        r.picture=n==6?14:11;
        r.item=1;
        label(r.text,text.scoutOmen(e.name));
        break;
    case 8:
        r.experience=150*e.level+b.roll(0,500)+(own?b.roll(0,1000):0);
        for (int level:{15,22,42,50})
            if (e.level>level) r.experience*=2;
        r.item=r.experience;
        r.picture=17;
        label(r.text,text.scoutArchive(e.name));
        break;
    case 9:
        r.movement=400;
        r.picture=22;
        r.item=21;
        label(r.text,text.scoutShortcut(e.name));
        break;
    case 10:
        if (!e.human) return;
        r.radius=10+3*std::min(3,rank)+3*own;
        r.picture=24;
        r.item=21;
        label(r.text,text.scoutLookout(e.name));
        break;
    case 11: case 12: case 13: {
        if (!e.human || e.water) return;
        r.unit=weighted(b,e.strays,197);
        if (r.unit<0) return;
        const int group=r.unit%14;
        int scale=group<5?b.roll(7,9):group<10?b.roll(4,6):group<12?b.roll(2,3):b.roll(1,2);
        r.event=2;
        r.amount=amount(int64_t(e.level)*e.attack*scale/3);
        if (r.amount<50) r.amount=b.roll(25,75);
        return;
    }
    case 14:
        if (!e.mithril) return;
        r.resource=r.picture=7;
        r.item=r.quantity=1+own;
        label(r.text,text.scoutMithril(e.name));
        break;
    case 15:
        r.event=3;
        r.quality=b.roll(0,2)==2?2:1;
        r.picture=8;
        label(r.text,text.scoutTreasure(e.name));
        break;
    case 16:
        if (!e.worn[0]) return;
        r.event=4;
        r.maximum=4;
        r.picture=9;
        label(r.text,text.scoutSpell(e.name));
        break;
    case 18:
        r.event=5;
        r.reward=b.roll(1,6);
        r.quantity=oneOf(r.reward,{3,5})?1:2;
        switch (r.reward) {
        case 1: label(r.text,text.improveSpellStrength(e.name)); break;
        case 2: label(r.text,text.improveSpellDamage(e.name)); break;
        case 3: label(r.text,text.improveSpellCriticalChance(e.name)); break;
        case 4: label(r.text,text.improveSpellCriticalDamage(e.name)); break;
        case 5: label(r.text,text.improvePhysicalCriticalChance(e.name)); break;
        case 6: label(r.text,text.improvePhysicalCriticalDamage(e.name)); break;
        }
        break;
    }
}
