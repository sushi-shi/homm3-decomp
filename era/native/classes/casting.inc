int strength(const Book& b,const Adventurer& h,const Officer& o,int mana,int maximum,int week,int area,bool boosted)
{
    auto s=h.career.skills;
    int orbs=sets[Orbs].count(h.worn);
    int n=h.primary[2]+20*(week==46)+20*boosted+5*h.worn[57]+20*h.worn[141]+3*(orbs>=3)+7*(orbs==4);
    if (grandmage(h) && mana>=percent(maximum,95)) n+=15;
    if (o.master) n+=o.path==5?10:o.path==24?15:0;
    if (o.inherited==5) n+=10;
    n+=skillAt(s[25],4,6,8,12,16);
    for (int i=14;i<=17;++i) if (s[i]) n+=b.measure("advanced_classes",Metric::Power,0,s[i],0,0,1000);
    n+=skillAt(s[18],3,4,5,6,8)+skillAt(s[7],1,2,3,5,7)+skillAt(s[24],1,2,3,5,7)+
        skillAt(s[8],2,3,4,5,7)+skillAt(s[11],0,0,0,2,3);
    if (sets[Basilisk].count(h.worn)>=3) n+=5;
    n=percent(n+h.discoveries[0],area<=36?120:area<=72?110:area<=108?100:area<=144?85:80);
    return std::max(1,enabled(b,SpellTrainer)?percent(n,75):n);
}

int thresholds(int n,std::initializer_list<int> values)
{
    return int(std::upper_bound(values.begin(),values.end(),n)-values.begin());
}

bool reduction(int id) {return oneOf(id,{27,28,30,31,32,33,54});}

int scaling(const Adventurer& h,int id,int ms)
{
    if (unsigned(id)>=70) return 0;
    for (int mask:{1,2,4,8}) if (h.worn[orb(mask)] && (spells[id].schools&mask)) ms+=5;
    if (id>=30 && id<=33) return std::min(99,ms/4+7);
    if (id==36) return std::min(100,ms/4+7);
    if (id==27 || id==28) return ms>=30?std::min(99,ms/5+5):gradeValue(thresholds(ms,{15,20,25}),3,5,8);
    if (id==54) return ms>=40?std::min(95,ms/5+4):2*thresholds(ms,{15,20,25,30,35});
    if (id==29) {
        constexpr int rates[]={0,2,5,8,10,12,15,17,20};
        return ms>=110?ms*3/10-10:rates[thresholds(ms,{20,25,30,40,50,65,85,100})];
    }
    if ((id>=43 && id<=47) || id==55) return thresholds(ms,{25,30,35,45,55,70,90,105,130,160,200,250});
    if (id==41 || id==42) return thresholds(ms,{25,65,105,160,250});
    if ((id>=49 && id<=52) || id==58) return thresholds(ms,{40,70,120,180,250});
    if (id==53) return ms>=150?ms/30:thresholds(ms,{35,45,75,110});
    if (id==48) return ms>=175?ms/30:thresholds(ms,{35,55,95,135});
    if (id>=66) return ms>=50?ms/25:ms>=30;
    return 0;
}

int spiritHealth(const Book& b,const Adventurer& h,int id,int ms,int upgrade)
{
    constexpr int factor[]={150,200,100,50};
    int mask=school(id);
    int base=b.measure("advanced_classes",Metric::Health,20*ms,h.career.skills[schoolSkill(mask)],0,1,10000000);
    int n=percent(base,factor[id-66]);
    if (h.worn[orb(mask)]) n=percent(n,125);
    if (oneOf(h.hero,{88,129})) n=percent(n,122+3*h.level);
    n=percent(n,100+4*upgrade);
    return std::max(1,amount(int64_t(n)+(h.worn[143]?1000:0)));
}

void summon(const Book& b,const CastContext& cast,const Adventurer& h,const CastOrder& order,
            int& creature,int& quantity,bool adventure)
{
    int id=cast.spell;
    if (b.has("remagic") || id<66 || id>69 || cast.elementalHp<=0) return;
    int ms=strength(b,h,order.officer,cast.mana,order.maximum,order.week,order.area,order.boosted);
    int total=spiritHealth(b,h,id,ms,enabled(b,SpellTrainer)?order.upgrade:0);
    int hp=cast.elementalHp, unit=cast.elemental;
    if (adventure && creature==cast.messenger && cast.messengerHp>0) {
        unit=cast.messenger; hp=cast.messengerHp;
    } else if (!adventure && cast.mastery==3 && cast.greaterHp>0 && h.career.skills[schoolSkill(school(id))]==5) {
        unit=cast.greater; hp=cast.greaterHp;
    }
    creature=unit; quantity=1+(total-1)/hp;
}

void officerSummon(const Book& b,const BattleCast& e,BattleCastResult& r)
{
    int id=e.cast.spell, side=e.battle.controller;
    if (id<66 || id>69 || side<0) return;
    if (e.armies>=20) {label(r.notice,b.text.advanced_classes.magic.armyFull()); return;}
    for (int row=0;row<11;++row) for (int i:{0,1}) {
        int hex=row*17+1+side*13+i;
        if (e.vacant[hex]) r.hexes[r.locations++]=hex;
    }
    if (!r.locations) { label(r.notice,b.text.advanced_classes.magic.noSummonSpace()); return; }
    int mask=school(id);
    int n=(e.order.officer.magic+1)*((e.cast.terrain&mask)?3:2);
    constexpr int elemental[]={114,113,115,112};
    r.quantity=e.leader.worn[orb(mask)]?percent(n,125):n;
    r.creature=elemental[id-66];
}

struct Lessons {int quota,probability;};
Lessons potential(const Book& b,const Adventurer& h)
{
    auto s=h.career.skills;
    bool adventure=explorer(h.hero), mage=!adventure && h.profession%2;
    int p=h.points[1]+(mage?40:adventure?25:10);
    int q=mage;
    if (s[18]) q+=thresholds(s[18],{1,3,5});
    if (h.worn[77] || h.worn[139]) p+=15;
    if (h.worn[76] || h.worn[139]) ++q;
    if (oneOf(h.career.path,{Battlemage,Druid}) || grandmage(h)) ++q;
    if (*std::max_element(s+14,s+18)<2) p-=25;
    return {q,b.measure("advanced_classes",Metric::Chance,100*p,s[18])/100};
}

void forces(const Book& b,const BattleCast& e,BattleCastResult& r)
{
    const auto& h=e.leader;
    auto& f=r.force;
    int week=e.order.week;
    bool human=e.order.humanBattle!=0;
    constexpr int extraSchools[]={2,4,8,1};
    f.weekSchool=human && week>=37 && week<=40?extraSchools[week-37]:0;
    f.quickLesson=human && e.cast.hero>=0 && h.human && enabled(b,SpellTrainer);
    if (human) f.hastened=f.slowed=0;
    if (e.cast.hero<0) return;
    f.master=(h.career.path&Mage) && h.career.level==4;
    int needed=oneOf(h.hero,{10,25,59,61,77,95,108,120,139})?5:
        oneOf(h.hero,{9,14,24,33,40,46,63,107,137})?10:oneOf(h.hero,{88,129})?25:0;
    f.special=needed>0 && h.level>=needed;
    int id=h.spellSpecialty;
    if (id>=13 && id<=39 && id!=37 && e.known) {
        int step=id==15?7:id==16?8:oneOf(id,{20,21,13,17})?10:oneOf(id,{19,24})?15:
            id==22?13:oneOf(id,{23,38,39})?12:id==18?16:1;
        f.expert=h.level/step;
    }
    if (!human) return;
    int books=sets[Tomes].count(h.worn);
    f.tomes=books==4 || (books==3 && chance(b,50));
    f.week=week==34?1:week==41?2:0;
    r.opening=week==31?41:week==32?43:week==33?46:0;
}

void castOffer(const Book& b,const BattleCast& e,BattleCastResult& r)
{
    const auto& h=e.leader; const auto& o=e.order;
    int id=e.cast.spell;
    if (!h.human || !oneOf(h.specialty,{8,24}) || o.automatic || e.battle.quick || id<10 || id>69) return;
    bool direct=id>=15 && id<=26;
    bool stat=(id>=41 && id<=53) || id==55;
    if (!direct && !stat && !reduction(id) && id!=36 && id<66) return;
    int cost=o.costs[std::min(3,h.career.skills[schoolSkill(school(id))])];
    if (cost<=0 || 2*cost>=e.cast.mana) return;
    int base=strength(b,h,o.officer,e.cast.mana,o.maximum,o.week,o.area,false);
    int boosted=strength(b,h,o.officer,e.cast.mana,o.maximum,o.week,o.area,true);
    int gain;
    if (direct) {
        int n=h.primary[2]*e.cast.factor+e.cast.effect[std::min(3,bestSchool(h,id))];
        n=percent(n,100+10*h.career.skills[25]);
        if (h.worn[orb(school(id))]) n=percent(n,125);
        gain=n/4;
    } else if (id>=66) {
        if (b.has("remagic")) return;
        gain=spiritHealth(b,h,id,boosted,o.upgrade)-spiritHealth(b,h,id,base,o.upgrade);
    } else gain=scaling(h,id,boosted)-scaling(h,id,base);
    if (gain>0) {
        r.charge=cost;
        const auto& text=b.text.advanced_classes.magic;
        const auto& offer=direct?text.boostDamage:id>=66?text.boostSummons:
            stat?text.boostPoints:text.boostPercent;
        label(r.prompt,offer(num::mana{cost},num::gain{gain}));
    }
}

int statBonus(const Adventurer& h,int id,int ms)
{
    int n=scaling(h,id,ms);
    n=reduction(id)?-n:n;
    if ((id==48 && sets[Angels].count(h.worn)>=5) || (id==53 && h.worn[151])) n+=2;
    if (id==43 && sets[Battle].count(h.worn)>=4) n+=4;
    if ((id==27 && h.worn[41]) || (id==54 && h.worn[56])) n-=5;
    return n;
}
int lessonEffect(int id)
{
    if (id==11 || id==13 || !target(id,0)) return 0;
    if (reduction(id)) return -1;
    return id==38?80:id==39?100:oneOf(id,{37,56})?5:1;
}
int specialtyEffect(const Adventurer& h,int id)
{
    if (id!=h.spellSpecialty) return 0;
    int base=h.level+h.primary[2];
    if (oneOf(id,{43,45,46})) return base/10;
    if (oneOf(id,{44,47,55})) return (base+5)/10;
    if (oneOf(id,{41,42,48})) return base/25;
    return id==53?base/20:0;
}

void beginCast(const Book& b,const BattleCast& e,BattleCastResult& out)
{
    const auto& h=e.leader; const auto& o=e.order;
    int id=e.cast.spell;
    if (id<10 || id>=70) return;
    auto& r=out.change; auto& p=out.practice;
    auto& f=p.state.force[o.side];
    if (oneOf(id,{28,30,44,53,58,29,31,43,55,42,52,32,41,48,49,45,27,33,46,50,54}))
        r.renew=e.cast.mastery<3?1:oneOf(id,{42,52,45,50,54})?3:2;
    if (h.human) {
        if ((id==38 && sets[Light].count(h.worn)>=5) || (id==39 && sets[Dark].count(h.worn)>=5))
            r.factor=percent(r.factor,150);
        if (id==36 && sets[Veil].count(h.worn)==3) r.mirror=1;
        int ms=strength(b,h,o.officer,e.cast.mana,o.maximum,o.week,o.area,o.boosted);
        r.effect+=statBonus(h,id,ms);
    }
    if (!e.battle.quick) r.effect+=specialtyEffect(h,id);
    if (o.week==30 && id==53 && !f.hastened) { f.hastened=1; r.pace=1; }
    if (o.week==29 && id==54 && !f.slowed) { f.slowed=1; r.pace=-1; }
    r.elemental=f.weekSchool && !f.grand && school(id)==f.weekSchool && chance(b,25);
    if (id==65 && o.humanBattle && e.subject.life==1 && e.health>=2000) {
        int cost=std::min(e.health/2000,std::max(0,r.mana-18));
        r.mana-=cost;
        if (cost) label(out.notice,b.text.advanced_classes.magic.cloneCost(str::hero{e.name},num::mana{cost}));
    }
    if (!enabled(b,SpellTrainer) || !h.human || !target(id,0)) return;
    int key=trainingTrack(id);
    r.effect+=lessonEffect(id)*p.upgrade[key];
    auto lessons=potential(b,h);
    if (p.state.lessons>=lessons.quota || !target(id,p.upgrade[key])) return;
    if ((!e.battle.quick || chance(b,30)) && chance(b,lessons.probability)) {
        r.lesson=1;
        ++p.progress[key];
    }
}

int duration(const Book& b,const Adventurer& h)
{
    auto w=h.worn;
    int n=h.primary[2]+13+5*w[76]+10*w[77]+15*w[78]+100*w[139];
    for (int i=14;i<=17;++i) if (h.career.skills[i]>=3) n+=2;
    if (h.career.skills[25]==5) n+=10;
    return b.measure("advanced_classes",Metric::Duration,n,0,0,0,1000);
}

void resolveCast(const Book& b,const BattleCast& e,BattleCastResult& out)
{
    const auto& h=e.leader; const auto& o=e.order;
    auto& r=out.finish; auto& p=out.practice;
    auto& state=p.state; auto& f=state.force[o.side];
    int id=e.cast.spell, notes=0;
    if (id<10 || id>=70) return;
    auto log=[&](const char* sound,const string& text) {
        if (notes>=4) return;
        auto& m=r.messages[notes++];
        label(m.sound,sound); label(m.text,text);
    };
    bool spent=o.spent!=0;
    const auto& words=b.text.advanced_classes.magic;
    auto recast=[&](const string& message) {
        spent=false; r.recast=1; ++f.casts;
        log("FORTUNE.wav",message);
    };
    if (spent && f.master && !o.elemental) {f.master=0; recast(words.masterCast());}
    if (spent && f.grand) {f.grand=0; recast(words.grandmasterCast());}
    if (spent && f.tomes && !f.week && !o.elemental && !f.master) {f.tomes=0; recast(words.tomeCast());}
    if (id==15 && h.human && !e.battle.quick && o.arrow && state.arrows<2 && o.arrows<=4*h.level) {
        ++state.arrows; r.arrow=1;
        log("CLIMAX.wav",words.arrowImproved());
    }
    if (id==64 && h.human && !e.battle.quick && h.career.skills[14]>=4 && spent && !f.grand &&
        chance(b,h.primary[2]+30)) recast(words.obstacleCast());
    if (spent && !e.battle.quick && !f.grand && !f.week && !o.elemental && !f.tomes && !f.master) {
        if (f.special) {f.special=0; recast(words.specialistCast());}
        else if (f.expert>0) {
            --f.expert;
            recast(words.spellSpecialtyCast());
            if (h.spellSpecialty>=13 && h.spellSpecialty<=39 && id!=h.spellSpecialty)
                for (int i=10;i<70;++i) if (i!=h.spellSpecialty) r.closed[i]=1;
        } else if (h.specialty==25 && state.sorcery<=thresholds(h.level,{20,40,50,80,100}) &&
            chance(b,h.level+9)) {
            ++state.sorcery; recast(words.sorceryCast());
            for (int i=10;i<70;++i) if (i>=27 || oneOf(i,{10,12,14})) r.closed[i]=1;
        } else if (h.specialty>=14 && h.specialty<=17 &&
            state.elemental<=thresholds(h.level,{25,40,60,80,100}) && chance(b,h.level+9)) {
            ++state.elemental; recast(words.schoolCast());
            if (schoolSkill(school(id))!=h.specialty)
                for (int i=10;i<70;++i) if (schoolSkill(school(i))!=h.specialty) r.closed[i]=1;
        }
    }
    if (spent && o.elemental && o.week>=37 && o.week<=40) recast(words.weekCast());
    if (spent && f.week>0 && !f.grand) {--f.week; recast(words.weekCast());}
    if (enabled(b,ShortSpells) && id>=27 && id<=62 && !oneOf(id,{35,37,38,39,40,47,56,57,59}))
        r.turns=duration(b,h);
    if (!enabled(b,SpellTrainer) || !h.human) return;
    auto lessons=potential(b,h);
    int key=trainingTrack(id);
    int goal=target(key,p.upgrade[key]);
    if (o.lesson && state.lessons<lessons.quota && goal && p.progress[key]>=goal) {
        ++p.upgrade[key]; ++state.lessons;
        log("CLIMAX.wav",words.lessonReached(str::spell{b.name(thingSpell,id)},num::lesson{p.upgrade[key]}));
    }
    int hit=o.hitSpell;
    if (hit<15 || hit>26 || state.lessons>=lessons.quota || !e.subject.life || !chance(b,lessons.probability)) return;
    bool free=hit==19 || hit>=24;
    if (e.subject.life==1 && !free) return;
    if (hit==18 && e.tier<=2) return;
    if (oneOf(hit,{22,23}) && e.tier<=0) return;
    if (hit==19 && (!h.career.skills[15] || !chance(b,25))) return;
    int over=p.progress[hit]-h.level-(h.worn[139] || h.worn[78]?5:0);
    if (b.roll(0,10)<=over) return;
    p.progress[hit]+=h.worn[139]?2:1;
    p.upgrade[hit]=p.progress[hit]; ++state.lessons;
    log("CLIMAX.wav",words.damageImproved(str::spell{e.name},num::bonus{p.upgrade[hit]}));
}

void watchSpell(const Book& b,const BattleCast& e,BattleCastResult& r)
{
    const auto& h=e.leader;
    int rank=h.career.skills[11], pieces=sets[Eagle].count(h.worn);
    if ((!rank && pieces<3) || !h.worn[0] || e.cast.spell<10 || e.known || h.career.skills[7]<e.cast.tier-2) return;
    int p=skillAt(rank,40,55,65,75,100)+15*h.worn[63]+20*h.worn[64]+25*h.worn[65];
    if (!chance(b,p)) return;
    r.learn=1;
    if (h.human) {
        r.lessonPower=pieces==3 && rank?2:1;
        label(r.notice,b.text.advanced_classes.magic.eagleEye(str::hero{e.name},
            str::spell{b.name(thingSpell,e.cast.spell)}));
    }
}

void battleCast(const Book& b,const BattleCast& e,BattleCastResult& r)
{
    switch (e.step) {
    case 1: summon(b,e.cast,e.leader,e.order,r.creature,r.quantity,false); break;
    case 2: watchSpell(b,e,r); break;
    case 3: officerSummon(b,e,r); break;
    case 4:
        switch (e.cast.spell) {
        case 12: r.bonus.health=e.health/2+e.health%2; r.bonus.damage=std::max(0,e.tier+2); break;
        case 46: r.bonus.defense=5; break;
        case 43: r.bonus.attack=e.cast.effect[3]; break;
        case 53: r.bonus.speed=1; break;
        case 54: r.bonus.speed=-1; break;
        case 24: r.bonus.morale=-1; break;
        case 25: r.bonus.morale=1; break;
        }
        break;
    case 5: castOffer(b,e,r); break;
    case 6: beginCast(b,e,r); break;
    case 7: resolveCast(b,e,r); break;
    case 8: forces(b,e,r); break;
    case 9:
        if (!e.order.humanBattle) break;
        if (e.order.week==44) r.gift.mana=10;
        if (e.order.week>=23 && e.order.week<=26) {
            constexpr int masks[]={2,1,8,4};
            for (int i=0;i<70;++i) if (i!=15 && school(i)==masks[e.order.week-23]) r.gift.spells[i]=1;
        }
        break;
    }
}
