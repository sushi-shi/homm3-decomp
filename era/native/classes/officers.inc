// The class and learned spell are saved on the companion's career.
// Current traits depend on the leader, equipment and confirmed stack credits.
constexpr int factionSpell[]={37,27,17,21,39,15,43,53,69};
constexpr int fireMageCredits=125;
constexpr int officerSchools[][14]={
    {11,13,15,16,17,18,19,20,21,22,23,24,25,26},
    {27,28,29,35,38,39,48,53,54,59,60,62,65,66}
};

bool canStudy(int path,int spell)
{
    if (path!=14 && path!=24) return false;
    const auto& school=officerSchools[path==24];
    return std::find(std::begin(school),std::end(school),spell)!=std::end(school);
}

constexpr const char* officerNames[]={
    "Recruit","Fighter","Ranger","Defender","Caster","Supporter","Leader","Scout","Undead","Fire Mage","",
    "Dragonslayer","Sniper","Retaliator","Arch Mage","Constructor","King","Prospector","Lich","Vampire","",
    "Paladin","Marksman","Avenger","Warden","Arcanist","General","Lancer","Necromant","Ancient"
};
constexpr const char* abilities[]={
    "Choose a class after defeating a stack.","Extra melee strike at mastery.","Extra ranged strike at mastery.",
    "Cripples attackers at mastery.","One more spell cast.","Strengthens the commander's passive.",
    "Raises nearby troops' attack, defense and speed.","Dodges attacks based on speed.","Can rise once after death.",
    "Attacks with Fireball.","","Strikes harder against seventh-tier troops.","Deals a share of the target's health.",
    "Counterattacks grow with each credit.","Choose an offensive spell.","Deploys machines in battle.",
    "Leadership earns career points.","Can collect resources with attacks.","Ranged attacks spread a Death Cloud.",
    "Drains life from actual damage.","","Deals extra damage to undead.","Shoots additional targets.",
    "Takes less damage while surrounded.","Choose a support spell.","Learns a second passive.",
    "Can frighten nearby enemies.","Gains damage for distance moved.","Raises undead with attacks.",
    "Inherits a former ability and improves a trait with each kill."
};
constexpr const char* passives[]={
    "Paladin - experience","Hierophant - tent healing","Temple Guardian - mana","Succubus - charm",
    "Soul Eater - skeletons","Brute - gold","Ogre Leader - ballista","Shaman - attack and defense",
    "Astral Spirit - weaken enemies"
};

using OfficerTraits=std::array<int,11>;
OfficerTraits officerTraits(int path,int k,int level,bool master)
{
    // Attack, defense, damage, HP, speed, spell, passive, aura,
    // flat speed, chance to resist and spell damage reduction.
    switch (path) {
    case 1: return {100,70,120+k/4*3,90,100,60,60,50,-1,0,5};
    case 11:return {100,70,150,90,90,70,70,60,-1,10,15};
    case 21:return {100,80,140,100,85,80,50,70,-1,15,10};
    case 2: return {120+k/2,75,100,90,100,75,75,50,-1,0,5};
    case 12:return {145,70,110,80,90,60,75,50,1,5,10};
    case 22:return {135,80,65,80,90,60,75,50,0,5,10};
    case 3: return {85,120+k/2,80,110+k/4,90,75,90,50,1,10,20};
    case 13:return {90,130+k/4,80,110+k/5,90,90,90,60,1,10,20};
    case 23:return {80,140+k/4,80,120+k/5,90,90,90,60,1,10,20};
    case 4: return {75,85,75,90,80,119+2*k+level,110,50,0,20,20};
    case 14:return {80,90,80,90,80,139+k+level,110,60,1,20,20};
    case 24:return {80,90,80,100,100,139+k+level,110,60,1,20,20};
    case 5: return {75,110,75,100,110,100+k/2,120+k+20*master,60,1,10,10};
    case 15:return {80,115,80,100,100,100+k/2,140+k/2,70,1,15,15};
    case 25:return {80,100,80,110,100,100+k/2,120+k,70,0,15,15};
    case 6: return {90,90,90,110,90,100,110,120+k,1,10,10};
    case 16:return {80,90,80,110,90,80,80,140,0,15,15};
    case 26:return {90,100,80,110,90,100,100,140,1,15,15};
    case 7: return {75,80,75,90,110+k/2,85,100,50,2,10,10};
    case 17:return {60,100,60,100,130,90,85,60,1,15,15};
    case 27:return {80,90,80,90,130,80,85,60,1,15,15};
    case 8: return {90,85,100,66+k,90,90,80,50,1,5,0};
    case 18:return {90,90,100,80+k/4,100,90,100,60,1,20,5};
    case 28:return {90,90,90,85+k/4,90,90,100,60,1,20,5};
    case 19:return {90+k/2,90,90,75+k/4,90,90,80,60,1,20,5};
    case 9: return {1,80,1,90+k/2,100,110+2*k,120,100,1,10,25};
    case 29:return {100,100,100,100,100,100,100,100,0,10,10};
    default:return {100,100,100,100,100,100,100,100,0,0,5};
    }
}

bool officerShoots(int path) { return oneOf(path,{2,12,22,18}); }
bool passive(const Officer& o,int faction) { return o.faction==faction || (o.second&(1<<faction)); }
int dodge(int speed) { return speed>=100?75:speed>80?60:speed>65?55:speed>50?50:speed; }

int creditCap(const Adventurer& h,const Commander& npc)
{
    if (h.commander==29) return 9999;
    int cap=(3+(h.hero==128))*(npc.level+1)+17;
    for (int id:npc.equipment)
        if (id==item::helmOfImmortality) cap+=30;
    return std::min(cap,9999);
}

void officerCareer(const Book& b,const OfficerCareer& e,OfficerCareerResult& r)
{
    const auto& h=e.leader;
    const auto& n=e.npc;
    const int p=h.commander, level=n.level+1;
    r.spell=canStudy(p,e.selected) ? e.selected : factionSpell[unsigned(n.faction)<9?n.faction:h.profession/2];
    r.maximum=creditCap(h,n);
    r.master=h.kills>(p==29?100:(3*level+17)/2);
    auto v=officerTraits(p,h.kills,level,r.master);
    int all=0;
    if (p==29) {
        for (int i=0;i<8;++i) v[i]+=e.ancient[i];
        if (e.inherited==5) v[6]+=20;
    } else if (r.master && oneOf(p,{18,19,28})) all=20;
    v[5]+=5*std::clamp(e.opal,0,10000);
    v[6]+=5*std::clamp(e.opal,0,10000);
    static constexpr struct { int hero, change[7]; } specialist[]={
        {4,{0,-20,10,-10,0,10,10}},{36,{10,0,-10,-20,0,10,10}},
        {105,{10,10,-10,-10,0,0,10}},{128,{-10,-10,10,10,0,10,0}}
    };
    for (auto& s:specialist)
        if (s.hero==h.hero) {
            for (int i=0;i<7;++i) v[i]+=s.change[i];
            v[8]+=h.level/20+1;
        }
    if (enabled(b,WeakOfficers))
        for (int i:{2,3,5,6}) v[i]-=25;
    if (h.worn[151]) {
        v[5]+=25;
        v[6]+=25;
    }
    for (int id:{155,153,161,163,166,54}) all+=10*h.worn[id];
    all+=15*h.worn[50];
    for (int i:{Soldier,Magus,Traveler})
        if (sets[i].count(h.worn)>=2) all+=10;
    for (int id:n.equipment)
        if (id==150) v[5]+=15+e.pendant/2;
        else if (oneOf(id,{152,153,155})) all+=10;
    if (p!=12 && (n.abilities&(1<<9))) {
        v[0]-=15;
        v[2]-=15;
    }
    if (officerShoots(p) && (n.abilities&(1<<4))) v[2]+=10;
    for (int i=0;i<8;++i) {
        int n=v[i]+all;
        if (i==6 && p==25) n/=2;
        r.traits[i]=std::clamp(n,(i==4 || i==7)?0:1,50000);
    }
    r.constant=v[8];
    r.dwarf=v[9];
    r.golem=v[10];
}

bool promotionFrom(int path,int next,int flags)
{
    if (next==29) return flags&2;
    if (path<1 || path>8) return false;
    return next==path+10 || next==path+20 || (path==8 && next==19);
}

void officerGrowth(const Book& b,const OfficerGrowth& e,OfficerGrowthResult& r)
{
    r.path=e.path;
    r.kills=e.kills;
    r.gain=-1;
    if (e.kind==0) {
        if (e.credits>=4) return;
        if (e.kills<e.maximum) {
            r.counted=1;
            ++r.kills;
            if (e.path==29) {
                r.gain=b.roll(0,7);
                r.amount=e.kills>100?4:2;
            }
        }
        // A canceled promotion is eligible again at the next battle.
        if (!e.credits && !e.path && r.kills>0) r.step=1;
        else if (e.path>=1 && e.path<=9 && r.kills>=30 && (!e.credits || r.kills==30) &&
                 (e.path!=9 || (e.unlock&2))) r.step=2;
    } else if (e.step==1 && e.answer>=1 && e.answer<=9 && (e.answer!=9 || (e.unlock&1)))
        r.path=e.answer;
    else if (e.step==2 && promotionFrom(e.path,e.answer,e.unlock)) {
        r.path=e.answer;
        r.kills=0;
        if (r.path==25) r.step=3;
    }
}

void officerLesson(const Book& b,const HeroLevel& e,OfficerLessonResult& r)
{
    if (e.human || !e.officer.status || e.level<6 || e.level>50) return;
    const int old=e.leader.commander;
    r.train=1;
    r.path=old;
    if (!old) {
        static constexpr int classes[]={1,2,3,6,7,8,9};
        r.path=classes[b.roll(0,6)];
    } else if (old<10 && e.level>=20 && e.leader.kills>=30 && chance(b,50)) {
        int choices[30]={};
        for (int i=11;i<=29;++i) choices[i]=promotionFrom(old,i,2);
        r.path=weighted(b,choices,30);
        r.kills=0;
        return;
    }
    r.kills=std::min(e.leader.kills+(old?b.roll(1,6):0),creditCap(e.leader,e.officer));
}

string officerNumbers(const int* v,int first)
{
    static constexpr const char* stats[]={"Attack","Defense","Damage","Health","Speed","Spell","Passive","Aura"};
    string text;
    for (int i=first;i<first+4;++i)
        text+=string(stats[i])+" "+to_string(v[i])+"%\n";
    return text;
}

void officerMenu(const Book& b,const OfficerMenu& e,OfficerMenuResult& r)
{
    const auto& text=b.text.advanced_classes.officers;
    auto locked=[&](int path){ return (path==9 && !(e.unlock&1)) || (path==29 && !(e.unlock&2)); };
    if (e.about) {
        if (locked(e.about)) {
            label(r.page[3],text.secretClass());
            label(r.page[0],e.about==9?text.earnCredits(fireMageCredits):text.solveRiddle());
        } else {
            auto values=officerTraits(e.about,0,1,false);
            if (enabled(b,WeakOfficers))
                for (int i:{2,3,5,6}) values[i]=std::max(1,values[i]-25);
            if (e.about==25) values[6]/=2;
            label(r.page[3],officerNames[e.about]);
            label(r.page[0],abilities[e.about]);
            label(r.page[1],officerNumbers(values.data(),0)+"Resist "+to_string(values[9])+"%");
            label(r.page[2],officerNumbers(values.data(),4)+"Protection "+to_string(values[10])+"%");
            if (e.about==29) label(r.page[4],text.inherit(officerNames[e.path]));
        }
        return;
    }
    label(r.confirm,text.acceptClass());
    if (e.step==3) {
        label(r.title,text.secondPassive());
        for (int i=0;i<9;++i) label(r.names[i+1],passives[i]);
        return;
    }
    if (e.step==1) label(r.title,text.firstClass());
    else {
        label(r.title,text.promote());
        label(r.info,text.promotionEffect());
        label(r.former,officerNames[e.path]);
    }
    for (int i=1;i<=29;++i) {
        if (!i || !*officerNames[i]) continue;
        label(r.names[i],locked(i)?text.secretClass():officerNames[i]);
        label(r.hints[i],locked(i)?text.locked():abilities[i]);
        r.offered[i]=e.step==1 ? i<=9 && !locked(i) : promotionFrom(e.path,i,e.unlock);
    }
}

void officerSecret(const Book& b,const OfficerSecret& e,OfficerSecretResult& r)
{
    const auto& text=b.text.advanced_classes.officers;
    static constexpr int order[]={44,46,42,40,45,43,41,47,48};
    r.unlock=e.unlock;
    r.clicks=e.clicks;
    r.sum=e.sum;
    if (e.kind==0 && e.number>=fireMageCredits && !(e.unlock&1)) {
        r.unlock|=1;
        label(r.message,text.classUnlocked(officerNames[9]));
    } else if (e.kind==1 && !(e.unlock&2)) {
        if (unsigned(e.clicks)>=9 || e.number!=order[e.clicks]) {
            r.clicks=r.sum=0;
            return;
        }
        ++r.clicks;
        r.sum+=e.number;
        if (r.clicks==9) {
            r.unlock|=2;
            label(r.message,text.classUnlocked(officerNames[29]));
        }
    } else if (e.kind==2 && !(e.unlock&2) && unsigned(e.number)<9) {
        label(r.message,text.ancientClue(num::choice{e.number+1},str::path{officerNames[order[e.number]-39]}));
    }
    if (r.unlock!=e.unlock) {
        label(r.sound,"ULTIMATEARTIFACT.wav");
        r.picture=1;
    }
}

// A commander's magic skill supplies protection in AC. The ordinary
// companion resistance curve is not applied a second time on the panel.
int officerProtection(const Officer& o,int resistance)
{
    static constexpr int magic[]={0,10,15,20,30,40};
    return std::clamp(o.golem+magic[o.magic]+rankValue(skill::resistance,resistance),0,100);
}

void officerStats(const Book&,const CommanderStats& e,CommanderStatsResult& r)
{
    const auto& o=e.officer;
    if (!o.level || unsigned(o.faction)>=9 || (e.context!=1 && e.context!=2)) return;
    r.spell=o.spell;
    if (e.context==2) {
        // Deployment applies percentages once to the complete formed stack.
        if (o.faction==7) r.share=50;
        r.closeShot=o.path==12 && o.master;
        r.slayer=o.path==11;
        r.bless=r.prayer=o.path==21 && o.master;
        return;
    }
    const auto& v=o.traits;
    r.attack=amount(int64_t(r.attack+e.heroAttack)*v[0]/100-e.heroAttack,1000);
    r.defense=amount(int64_t(r.defense+e.heroDefense)*v[1]/100-e.heroDefense,1000);
    r.hp=std::clamp(percent(r.hp,v[3]),1,1000000);
    r.high=std::min(1000000,percent(r.high,v[2]));
    r.low=e.npc.abilities&(1<<2)?r.high:r.high/2;
    r.speed=std::clamp(percent(r.speed,v[4])+o.constant,1,99);
    r.resistance=officerProtection(o,e.heroResistance);
    if (o.path) label(r.title,officerNames[o.path]);
    label(r.description,string(r.title)+"  Level "+to_string(o.level)+"\nExperience "+to_string(e.npc.experience)+
        "\nHP "+to_string(r.hp)+"   Damage "+to_string(r.low)+"-"+to_string(r.high)+"\n"+
        officerNumbers(v,4)+"Resistance "+to_string(r.resistance)+"%");
}

void officerAura(const Book&, const OfficerAura& e,OfficerAuraResult& r)
{
    const auto& o=e.officer;
    if (o.path!=6 && !e.helm && o.inherited!=6) return;
    r.active=1;
    r.strength=4*o.traits[7]/100;
    r.speed=2*o.traits[7]/100;
    r.radius=o.path==6 && o.master?3:2;
}

int spellEffect(int spell,int power)
{
    switch (spell) {
    case 27: case 28: return std::clamp(100-power/5,20,80);
    case 29: return std::clamp(power/10+8,2,100);
    case 38: case 39: return 10*power;
    case 48: return std::clamp(power/40,2,100);
    case 53: return std::clamp(power/30,2,100);
    case 54: return std::clamp(100-power/4,20,90);
    case 60: return 20*power;
    default: return 0;
    }
}

void officerSpell(const Book&,const OfficerSpell& e,OfficerSpellResult& r)
{
    const auto& o=e.officer;
    const int id=e.casting,power=o.traits[5];
    r.effect=spellEffect(id,power);
    r.scaled=r.effect!=0;
    r.flat=oneOf(id,{38,39,60});
    if (e.target) {
        r.charge=(o.faction==1 && id==27) || (o.faction==6 && id==43);
        if (o.faction==4) {
            static constexpr int healing[]={85,100,150,200,250,350};
            r.heal=percent(healing[o.magic],power);
        } else if (o.faction==7) {
            for (int limit:{125,175,250,350,500}) r.haste+=power>=limit;
        }
    }
    if (o.faction==8) {
        int l=o.level,m=o.magic,factor=l>=55?25:l>=50?20:l>=30?10:5;
        int hp=percent((30+factor*l)*m,power);
        if (o.hero==88 || o.hero==129) hp=percent(hp,3*l+122);
        r.summonedHP=std::clamp(hp+1000*e.scroll,1,1000000);
        r.low=std::clamp((l+2)*m*power/150,1,1000000);
        r.high=std::clamp((l+8)*m*power/100,1,1000000);
    }
}

void officerBook(const Book& b,const CommanderStudy& s,CommanderBook& book)
{
    if (s.path!=14 && s.path!=24) return;
    book.available=1;
    book.initial=factionSpell[s.faction];
    label(book.title,b.text.advanced_classes.officers.chooseSpell());
    label(book.confirm,"Confirm");
    std::copy_n(officerSchools[s.path==24],14,book.spells);
}

void officerStudy(const Book& b,const HeroCommand& e,HeroCommandResult& r)
{
    const auto& s=e.study;
    if (e.view!=SheetOfficer || !e.interactive || !canStudy(s.path,s.spell)) return;
    const int initial=factionSpell[s.faction];
    if (!s.known && s.spell!=initial) {
        const auto& text=b.text.advanced_classes.officers;
        static constexpr int credits[]={5,10,20,30,50};
        int index=std::clamp(s.level,1,5)-1;
        int price=b.measure("advanced_classes",Metric::Cost,5000,0,index+1,1);
        if (s.gold<price || s.kills<credits[index]) {
            r.action=CommandNotice;
            label(r.prompt,text.spellRequires(num::credits{credits[index]},num::gold{price}));
            return;
        }
        r.price=price;
        r.amount=credits[index];
        if (e.phase==CommandStart) {
            r.action=CommandConfirm;
            label(r.prompt,text.learnSpell(str::spell{b.name(thingSpell,s.spell)},num::gold{r.price},
                                           num::credits{r.amount}));
            return;
        }
        r.study.sound=1;
    }
    r.action=CommandStudy;
    r.study.selected=!s.mark?s.current:s.current==s.spell?initial:s.spell;
}
