bool officer(int unit) {return unit>=174 && unit<=191;}
bool bolt(int spell) {return (spell>=15 && spell<=26) || spell==57;}

int protectedDamage(int n,const Adventurer& h)
{
    return std::max(0,n-50*(h.worn[37]+h.worn[39]+h.worn[43]));
}

struct OfficerDamage {int damage,cost,factor;};
OfficerDamage commanderDamage(const Book& b,const Adventurer& h,const Officer& o,int mana,int multiplier,
                              int id,int unit,const Adventurer* guard,bool live)
{
    constexpr int forces[]={20,20,30,60,100,200};
    constexpr int factors[]={75,90,100,140,75,70,50,70,75,60,60,100};
    constexpr int surcharge[]={1,2,3,15,12,5,5,7,7,9,9,15};
    bool direct=id>=15 && id<=26;
    int factor=direct?factors[id-15]:0;
    int cost=o.magic+(direct?surcharge[id-15]:0);
    int level=o.level;
    int n=forces[o.magic]+level*(1+thresholds(level,{21,31,41,46,51}));
    n=percent(n,100+10*h.career.skills[25]);
    n=percent(n,multiplier+o.traits[5]-100+level);
    n=percent(n,factor);
    if (mana<cost) n/=2;
    n=percent(n,unit==32?60:unit==33?40:unit==116?20:unit==117?5:100);
    if (guard) {
        int resistance=rankValue(26,guard->career.skills[26]);
        n=protectedDamage(percent(n,100-resistance),*guard);
        auto w=guard->worn;
        if (live && chance(b,resistance+10*w[57]+15*w[58]+20*w[59])) n=0;
    }
    return {n,cost,factor};
}

int weekDamage(const Book& b,int n,int w,const DamageTeam& own,int id,BattleDamageResult* live)
{
    if (w==36) n=amount(int64_t(n)+own.mana);
    if (w==8 && live) live->school.mana=3;
    int mask=school(id);
    if ((mask==4 && oneOf(w,{3,16})) || (mask==2 && oneOf(w,{4,18})) ||
        (mask==1 && oneOf(w,{2,14})) || (mask==8 && oneOf(w,{1,12}))) n=percent(n,125);
    if (w==7) n=percent(n,75);
    if (w==10) n=percent(n,110);
    if (w==42) n=percent(n,120);
    if (w==43) {
        int rate=100;
        for (int i=14;i<=17;++i) if (own.career.skills[i]) rate+=5;
        n=percent(n,rate);
    }
    if (w==45) n=percent(n,100+own.leader.level);
    if (id==15) n=amount(int64_t(n)*(w==9?2:w==13?3:w==15?5:1));
    if (w==11 && id==18) n=percent(n,130);
    if ((w==17 && id==17) || (w==19 && id==16) || (w==21 && id==21)) n=percent(n,live?b.roll(120,200):160);
    return n;
}

// Estimates and actual strikes share the deterministic modifiers. Only
// a resolved hit consumes random rolls, charges mana or awards credit.
int spellHit(const Book& b,const DamageContext& e,int n,BattleDamageResult* live)
{
    const auto& a=e.impact.source.stack; const auto& d=e.impact.target.stack;
    int side=e.battle.controller,id=e.spell;
    if (side<0 || d.side<0 || unsigned(id)>=70) return n;
    const auto& own=e.teams[side]; const auto& foe=e.teams[1-side];
    const auto& home=e.teams[d.side]; const auto& m=e.school; const auto& o=own.officer;
    auto h=spellLeader(own), rival=spellLeader(foe);
    bool present=h.hero>=0, opposed=rival.hero>=0, cast=m.order==7 && id>=10;
    auto guard=home.leader.hero>=0?(d.side==side?&h:&rival):nullptr;
    bool quick=e.battle.quick!=0, reduced=false;
    const auto& text=b.text.advanced_classes.magic;
    int notes=0;
    auto note=[&](const string& line){if (live && notes<2) label(live->school.notes[notes++],line);};
    auto show=[&](int effect,const char* sound=""){
        live->cue.effect=effect; live->cue.delay=100;
        if (*sound) label(live->cue.sound,sound);
    };
    auto crit=[&](){return critical(h,opposed?&rival:nullptr,o,m.week,m.shocked);};
    if (cast) {
        if (live && present && id<=26) live->school.lesson=1;
        if (present && m.boosted) n=percent(n,125);
        if (opposed && !officer(d.unit)) n-=percent(n,rankValue(26,rival.career.skills[26]));
        if (opposed && rival.career.path==Mage && n>1) n=percent(n,80);
    }
    if (m.opening && present && h.career.path==Battlemage) n=amount(int64_t(n)*3);
    if (m.order==5 && officer(a.unit) && present) {
        bool trainer=enabled(b,SpellTrainer);
        const auto& aim=m.aim;
        if (live && (a.unit-174)%9==5 && m.gold<1000000 && aim.count>0) {
            auto owner=aim.side==side?&h:opposed?&rival:nullptr;
            int arrow=share(h,15,m.power,trainer?m.arrowUpgrade:0);
            auto shot=commanderDamage(b,h,o,own.mana,arrow,15,aim.unit,owner,true);
            int life=amount(int64_t(aim.count)*aim.health-aim.wound);
            int gain=std::min(1000000-m.gold,percent(std::min(life,shot.damage),o.traits[6]));
            if (gain) {
                live->school.gold=gain;
                note(b.text.advanced_classes.battle.bruteGold(gain));
            }
        }
        auto attack=commanderDamage(b,h,o,own.mana,share(h,id,m.power,trainer?m.upgrade:0),id,d.unit,guard,live!=nullptr);
        n=attack.damage; reduced=true;
        if (live && !m.paid) live->school.cost=attack.cost;
        if (live && side!=d.side) {
            auto odds=crit();
            odds.chance+=15*((o.master && o.path==4)+(o.inherited==4))+10*(o.master && o.path==14);
            if (chance(b,odds.chance)) {n=percent(n,odds.power); show(82);}
        }
    }
    if (live && cast && present && n>0) {
        live->school.dealt=std::min(n,e.impact.target.hp);
        if (own.human && side!=d.side) {
            auto odds=crit();
            if (chance(b,odds.chance)) {
                if (id>=24 && id<=26) odds.power-=25;
                n=percent(n,odds.power); show(82);
            }
        }
    }
    if (officer(d.unit) && guard) {
        int defense=officerProtection(home.officer,guard->career.skills[skill::resistance]);
        n=percent(e.base,100-defense);
        reduced=false;
    }
    if (!reduced && guard && (id==11 || id==13 || bolt(id))) n=protectedDamage(n,*guard);
    bool traps=opposed && rival.career.skills[14]>=4 && !quick && oneOf(m.order,{1,3}) && a.unit>=0;
    if (live && id==11 && traps) {
        if (a.speed>3) {
            int loss=m.tier<=3?b.roll(1,2):m.tier==4?b.roll(1,3):b.roll(2,5);
            live->school.stride=-std::min(a.speed-3,loss);
            note(text.mineSlows());
        }
        if (m.mines>0 && !b.roll(0,7)) {
            n=amount(int64_t(n)+percent(amount(int64_t(a.count)*a.health),foe.power/2+10)+1500);
            live->school.mine=1; show(9,"ExplosionMine.wav"); note(text.secondMine());
        }
    }
    if (live && id==13 && traps && n>0 && a.side==d.side && a.slot==d.slot) {
        if (m.wall>0 && n>10) {
            live->school.influence={13,15,3};
            n=amount(int64_t(n)*(m.wall>5?4:2));
            show(m.wall>5?9:53,m.wall>5?"FIREBALL.wav":"ExplosionMine.wav");
        } else if (m.wall<=0) live->school.influence={13,5,3};
    }
    auto s=h.career.skills;
    if (live && cast && present && n>0 && !quick) {
        auto& r=live->school;
        if (id==15 && *std::max_element(s+14,s+18)>=4) r.arrow=1;
        if (own.human && !m.automatic) {
            if (id==21 || id==22) r.burn=n/(s[14]==5?2:3);
            if (oneOf(id,{16,20}) && s[16]>=4) {
                r.speed=-std::clamp(d.speed-3,0,s[16]==5?2:1);
                note(text.iceSlows());
            } else if (oneOf(id,{18,23}) && s[17]>=4) {
                r.defense=-std::clamp(d.defense,0,s[17]==5?4:2);
                note(text.earthBreaksArmor());
            } else if (oneOf(id,{21,22}) && s[14]>=4) {
                r.influence={21,d.side==0 && d.slot==0?2:1,3};
                note(text.targetBurns());
            } else if (oneOf(id,{17,19,57}) && s[15]>=4) {
                r.influence={19,2,3}; note(text.targetShocked());
            }
        }
    }
    if (cast && present) {
        n=weekDamage(b,n,m.week,own,id,live);
        if (n>0 && machine(d.unit) && bolt(id)) {
            if (live && own.ward==3 && own.resisted<h.level && n>d.health) {
                live->school.gains=1;
                note(b.text.advanced_classes.battle.machineEfficiency(own.name));
            }
            if (guard && home.ward) n/=2;
        }
    }
    return n;
}

int piercing(const Adventurer& h)
{
    int p=5*h.worn[141]+10*h.worn[150]+5*(sets[Orbs].count(h.worn)==4);
    if ((h.career.path&Mage) && h.career.level>=4) p+=h.career.level==5?25:15;
    return p;
}

void resistance(const BattleEstimate& e,BattleEstimateResult& r)
{
    const auto& hit=e.hit; const auto& d=hit.impact.target.stack;
    if (d.side<0) return;
    const auto& home=hit.teams[d.side]; const auto& foe=hit.teams[1-d.side];
    const auto& check=e.resistance;
    bool present=home.leader.hero>=0, own=present && hit.caster.hero==home.leader.hero;
    int n=r.chance;
    if (!check.friendly && hit.caster.hero>=0 && hit.caster.hero==foe.leader.hero &&
            (d.unit<145 || d.unit>149) && (hit.spell!=61 || check.shooter))
        n=std::max(0,n-piercing(spellLeader(foe)));
    if (present && !own) {
        if (!hit.battle.round && home.career.path==Hunter) n+=50;
        if (officer(d.unit)) n+=home.officer.dwarf;
        auto h=spellLeader(home);
        n+=5*(h.worn[57]+h.worn[58]+h.worn[59])+10*h.worn[64];
        if (home.career.skills[16]>=4 && check.antiMagic) n+=15;
        if (home.aura) {
            constexpr int adjacent[2][3][5]={
                {{1,19,35,-1,-1},{35,53,69,-1,-1},{137,155,171,-1,-1}},
                {{14,15,31,48,49},{49,48,65,82,83},{151,150,167,184,185}}
            };
            for (int i=0;i<3 && d.hex>=0;++i)
                if (check.posts[i]) for (int hex:adjacent[d.side][i]) if (hex==d.hex) n+=5+5*home.aura;
        }
    }
    if (present && machine(d.unit) && bolt(hit.spell) && home.ward>=2) n=100;
    r.chance=std::clamp(n,0,100);
}

void estimate(const Book& b,const BattleEstimate& e,BattleEstimateResult& r)
{
    const auto& hit=e.hit;
    const auto& text=b.text.advanced_classes.battle;
    switch (hit.step) {
    case 3: summon(b,e.cast,e.leader,e.order,r.creature,r.quantity,true); break;
    case 5: r.damage=spellHit(b,hit,r.damage,nullptr); break;
    case 6: {
        int side=hit.battle.controller;
        if (side<0) break;
        const auto& own=hit.teams[side];
        if (own.officer.path==24)
            label(r.help,b.text.advanced_classes.magic.commanderEffect(spellEffect(hit.spell,own.officer.traits[5])));
        if (own.officer.path!=14) break;
        auto h=spellLeader(own), rival=spellLeader(hit.teams[1-side]);
        int rate=share(h,hit.spell,hit.school.power,enabled(b,SpellTrainer)?hit.school.upgrade:0);
        auto shot=commanderDamage(b,h,own.officer,own.mana,rate,hit.spell,hit.impact.target.stack.unit,
            rival.hero>=0?&rival:nullptr,false);
        label(r.help,b.text.advanced_classes.magic.commanderDamage(num::damage{shot.damage},
            num::factor{shot.factor},num::mana{shot.cost}));
        break;
    }
    case 7: resistance(e,r); break;
    case 8: {
        int side=hit.impact.source.stack.side;
        if (side<0) break;
        auto h=spellLeader(hit.teams[side]);
        auto luck=h.hero<0?fortune(e.luck,0,false,0,false):
            fortune(e.luck,h.career.skills[9],h.specialty==9,h.level,sets[Fortune].count(h.worn)==4);
        r.chance=luck.chance; r.damage=std::min(1000,luck.power);
        if (e.luck) label(r.help,(e.luck>0?text.goodLuck:text.badLuck)(hit.impact.source.name));
        break;
    }
    case 9: {
        const auto& ray=e.artillery;
        if (ray.blocked) {
            r.damage=0;
            label(r.help,text.blockArtillery(hit.teams[1-ray.side].name));
        } else {
            const auto& h=hit.teams[ray.side];
            r.damage=amount((int64_t(hit.base)+ray.bonus)*ray.multiplier*h.efficiency/100,
                std::max(0,hit.impact.target.hp-1));
            label(r.help,text.magicArtillery(str::hero{h.name},num::damage{r.damage}));
        }
        break;
    }
    }
}

void machineDamage(const Book& b,const BattleDamage& e,BattleDamageResult& r)
{
    const auto& hit=e.hit; const auto& impact=hit.impact;
    const auto& a=impact.source.stack; const auto& d=impact.target.stack;
    const auto& physical=hit.physical;
    auto& p=r.physical; auto& extra=r.secondary;
    int owner=hit.battle.controller;
    if (a.side<0 || d.side<0 || owner<0) return;
    const auto& team=hit.teams[a.side]; const auto& opponent=hit.teams[1-a.side];
    auto v=physical.plans[a.side].levels;
    bool shot=impact.ranged && !physical.opening && hit.battle.order==7;
    if (shot && impact.kind==1 && a.unit==146) {
        if (team.leader.hero>=0) {
            int rank=v[12];
            if (rank) {
                auto old=a.side?e.right:e.left; auto edits=a.side?r.right:r.left;
                bool inferno=rank==3 && !old[cell::firedVolley];
                extra.effect=inferno?9:53; extra.radius=inferno?2:1;
                extra.nearby=r.damage/gradeValue(rank,5,3,2);
                edits[cell::firedVolley]={1,1};
            }
            rank=v[13];
            if (rank) {
                r.damage=amount(int64_t(r.damage)+gradeValue(rank,20,30,50)+team.power*gradeValue(rank,5,10,15));
                if (rank==3) {
                    auto foe=spellLeader(opponent);
                    auto odds=critical(spellLeader(team),foe.hero<0?nullptr:&foe,team.officer,hit.school.week,
                        physical.target.turns[19]>0);
                    if (chance(b,odds.chance)) {r.damage=percent(r.damage,odds.power); extra.flash=82;}
                }
            }
            rank=v[14];
            if (chance(b,gradeValue(rank,15,20,50))) {
                int i=b.roll(0,6)/2;
                constexpr int powers[]={20,30,50,80};
                extra.spell=15+i;
                extra.power=std::max(1,team.power/gradeValue(rank,4,2,1))*powers[i];
            }
        }
        int rank=physical.plans[owner].levels[2], hits=(e.targetMark&cell::cripplingMask)>>cell::cripplingShift;
        constexpr int rates[][3]={{50,25,10},{75,30,15},{100,35,20}};
        if (rank && hit.teams[owner].leader.hero>=0 && chance(b,rates[rank-1][std::min(hits,2)])) {
            p.attack=-std::clamp(d.attack-1,0,4); p.defense=-std::clamp(d.defense-1,0,4);
            p.speed=-std::clamp(d.speed-3,0,1);
            if (rank==3) {
                constexpr int scales[]={1,2,3,4,5,10,15,25,100,1000};
                int loss=scales[thresholds(d.health,{21,51,76,101,201,401,601,1001,100001})];
                extra.health=-std::clamp(d.health-3,0,loss);
            }
            if (hits<3) r.targetMark={1,e.targetMark+(1<<cell::cripplingShift)};
            p.shown[0]=14; label(r.cue.sound,"DWRFDFND.wav");
        }
    }
    if (shot && oneOf(impact.kind,{1,3}) && team.leader.hero>=0 && v[17] &&
        !oneOf(d.unit,{33,52,53,82,83,114,116,117,121,125,129,130,131,155,158,164,195}) &&
        !(physical.target.turns[31]>0 && physical.target.rank[31]==3)) {
        auto h=spellLeader(team);
        if (h.worn[5]) {
            p.burn=percent(r.damage,gradeValue(v[17],10,15,30)+5*h.worn[81]);
            if (p.burn) p.casts[0]={21,!d.side && !d.slot?2:1,3};
        }
    }
    int trap=physical.plans[d.side].levels[15];
    if (trap && (d.unit==148 || (trap==3 && machine(d.unit))) && hit.teams[d.side].leader.hero>=0 &&
        physical.human && !impact.ranged && oneOf(impact.kind,{0,2}) && impact.target.hp>0 && r.damage>=impact.target.hp) {
        int rank=team.leader.hero>=0?team.career.skills[26]:0;
        extra.recoil=amount((int64_t(a.count)*a.health/4+gradeValue(trap,2000,2500,3500))*(100-5*rank)/100);
        label(extra.cue.message,b.text.advanced_classes.battle.boobyTrap(impact.target.name));
        label(extra.cue.sound,"ExplosionMine.wav"); extra.cue.effect=9; extra.cue.delay=100;
    }
}
