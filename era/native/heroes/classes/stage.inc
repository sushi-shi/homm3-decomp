bool troop(const Fighter& f) {return f.unit>=0 && !siegeUnit(f.unit);}
bool hybrid(const Adventurer& h,int path) {return h.career.path==path && h.career.level>=4;}

void enchant(BattleStageResult& r,int scope,int side,int spell,int turns,int rank,int effect=0)
{
    for (auto& c:r.casts) if (!c.scope) {
        c={scope,side,spell,turns,rank,effect};
        return;
    }
}

void amplify(FighterStats& t,int rate)
{
    t.attack=percent(t.attack,rate); t.defense=percent(t.defense,rate);
    t.health=percent(t.health,rate); t.low=percent(t.low,rate);
    t.high=percent(t.high,rate); t.speed=percent(t.speed,rate);
}

void field(const Book& b,const BattleStage& e,BattleStageResult& r,int side)
{
    const auto& h=e.leaders[side]; const auto& o=e.officers[side];
    auto w=h.worn,s=h.career.skills;
    int scouting=0,bonus=0;
    if (e.human && w[52] && w[53] && s[3]) {
        scouting=b.roll(1,4);
        bonus=scouting==3?b.roll(3,7)+h.level/7:scouting==4?b.roll(1,2)+h.level/20:b.roll(1,4)+h.level/10;
        if (e.shown) {
            const auto& text=b.text.advanced_classes.battle;
            const auto& preparation=scouting==1?text.scoutAttack:scouting==2?text.scoutDefense:
                scouting==3?text.scoutHealth:text.scoutSpeed;
            label(r.dialogs[side].text,preparation(str::hero{e.names[side]},num::bonus{bonus}));
        }
    }
    int aid=100+2*s[27]+(h.specialty==27?(h.level+10)/15+1:0);
    int power=100+5*(sets[Soldier].count(w)>=2);
    if ((h.career.path&Warrior) && h.career.level>=4) power+=h.career.path!=Warrior?10:h.career.level==5?20:15;
    int angels=e.human?sets[Angels].count(w):0;
    int slow=0;
    if (e.present[1-side]) {
        auto enemy=e.leaders[1-side].worn;
        slow=enemy[164]+enemy[169]+enemy[168];
    }
    int life=100+2*w[94]+4*w[95]+6*w[96];
    for (int i=0;i<21;++i) {
        int at=21*side+i;
        const auto& f=e.stacks[at]; auto& t=r.stacks[at];
        if (f.unit<0) continue;
        if (troop(f) && f.count) {
            switch (scouting) {
            case 1: t.attack+=bonus; break;
            case 2: t.defense+=bonus; break;
            case 3: t.health+=std::max(1,percent(t.health,bonus)); break;
            case 4: t.speed+=bonus; break;
            }
            if (s[27]) t.health=std::max(t.health+1,percent(t.health,aid));
        }
        if (t.high>0 && power>100) t.high=std::max(t.high+1,percent(t.high,power));
        if (f.unit==146 && f.count && e.specialtyUnit[side]==146) {t.low+=h.level/8; t.high+=h.level/8;}
        if (i==e.officerSlot[side] && passive(o,7)) {
            int rate=percent(25,o.traits[6]);
            t.attack+=percent(h.primary[0],rate)-(o.faction==7?h.primary[0]/2:0);
            t.defense+=percent(h.primary[1],rate)-(o.faction==7?h.primary[1]/2:0);
        }
        if (!troop(f)) continue;
        if (angels>=5 && f.count) {
            t.health=percent(t.health,angels==5?105:120);
            t.speed+=angels-4;
        }
        t.speed-=std::clamp(t.speed-3,0,slow);
        if (w[162] && f.count) ++t.high;
        if (w[167]) t.health=percent(t.health,110);
        if (w[103] && f.living) t.health+=2;
        if (w[104] && f.undead) {++t.attack; ++t.defense; ++t.speed;}
        if (w[13] && oneOf(f.tier,{0,1})) t.health+=f.tier+1;
        if (life>100 && f.living) t.health=percent(t.health,life);
    }
    if (w[15]) enchant(r,3,side,36,e.tactics && e.toggle[side] && s[19]?2:1,3);
}

void deployment(const Book& b,const BattleStage& e,BattleStageResult& r,int side,bool second)
{
    const auto& h=e.leaders[side]; const auto& o=e.officers[side];
    auto s=h.career.skills;
    int pace=s[0]?1+(h.specialty==0?h.level/15+1:0):0;
    if (s[2]==4 || (!second && s[2]==5)) ++pace;
    int supply=h.worn[5]?gradeValue(e.plans[side].levels[3],1,1,2):0;
    int n=s[19],skill=rankValue(19,n),speed=skillAt(n,0,1,1,2,2),damage=n==5;
    if (n && oneOf(h.hero,{118,131})) {
        skill+=h.level/7; damage+=h.level>=10; speed+=h.level>=20;
    }
    for (int i=0;i<21;++i) {
        int at=21*side+i;
        const auto& f=e.stacks[at]; auto& t=r.stacks[at];
        if (!troop(f)) continue;
        bool mobile=!f.summoned && f.count>0;
        bool shoot=hybrid(h,Hunter) && !f.summoned && !officer(f.unit) && f.shooter;
        if (second) {
            if (mobile) t.speed-=pace;
            if (shoot && t.speed>50) t.speed-=50;
            if (mobile) t.speed-=supply;
            t.speed=std::max(1,t.speed);
            continue;
        }
        if (mobile) t.speed+=pace;
        if (n && f.count) {
            t.speed+=speed; t.attack+=skill; t.defense+=skill; t.high+=damage;
        }
        if (i<=10 && h.career.path==Warrior && h.career.level==5 &&
            ((f.unit>=174+9*side && f.unit<=182+9*side) || f.hex==20+10*side)) amplify(t,120);
        if (shoot) t.speed+=50;
        if (i==e.officerSlot[side] && officer(f.unit) && f.count) {
            auto v=o.traits;
            if (t.casts>0) --t.casts;
            if (enabled(b,WeakOfficers)) {
                t.attack-=h.primary[0]-h.primary[0]/4;
                t.defense-=h.primary[1]-h.primary[1]/4;
            }
            t.attack=percent(t.attack,v[0]); t.defense=percent(t.defense,v[1]);
            t.speed=std::max(1,percent(t.speed,v[4])+o.constant);
            t.low=percent(t.low,v[2]); t.high=percent(t.high,v[2]);
            t.health=std::max(1,percent(t.health,v[3]));
            if (officerShoots(o.path)) { t.shooter=1; t.shots=24; }
            if (oneOf(o.path,{4,14,24})) ++t.casts;
            if (oneOf(o.path,{8,18,28})) t.undead=t.steady=1;
            if (o.path==9) t.circling=t.shooter=t.shots=0;
            if (o.path==16 && o.master) t.steady=1;
        }
        if (mobile) t.speed+=supply;
    }
}

void siege(const BattleStage& e,BattleStageResult& r,int side)
{
    int n=e.leaders[side].career.skills[10];
    if (!n) return;
    for (int i=side*21;i<side*21+21;++i) {
        const auto& f=e.stacks[i]; auto& t=r.stacks[i];
        if (f.unit<0) continue;
        if (machine(f.unit) && f.count) t.health=percent(t.health,100+rankValue(10,n));
        if (e.fort>0) t.attack+=skillAt(n,2,3,4,6,8);
        if (f.shooter) t.high+=skillAt(n,1,1,2,2,3);
    }
}

void firstRound(const Book& b,const BattleStage& e,BattleStageResult& r,int side)
{
    const auto& h=e.leaders[side]; const auto& o=e.officers[side];
    auto v=e.plans[side].levels;
    bool led=e.present[side]!=0, commanded=e.officerSlot[side]>=0;
    int enemy=1-side;
    const auto& foe=e.officers[enemy];
    bool warcry=e.present[enemy] && hybrid(e.leaders[enemy],Battlemage);
    bool peace=e.officerSlot[enemy]>=0 && passive(foe,8);
    int rate=std::clamp(99-foe.level/5-foe.traits[6]/20,1,100);
    auto complete=[&](Set id){return led && e.human && sets[id].count(h.worn)==int(sets[id].items.size());};
    bool battle=complete(Battle);
    int64_t total=1;
    bool tent=false;
    FighterStats* slowest=nullptr;
    for (int i=0;i<21;++i) {
        int at=21*side+i;
        const auto& f=e.stacks[at]; auto& t=r.stacks[at];
        if (f.unit<0) continue;
        if (f.unit==147) tent=true;
        if (f.count && (f.unit<146 || f.unit>149)) total+=int64_t(f.count)*t.health;
        if (led && f.count) {
            if (f.unit==146) t.health+=rankValue(20,h.career.skills[20]);
            if (v[8]==3) {
                t.attack+=f.treated[0]; t.defense+=f.treated[1]; t.speed+=f.treated[4];
                if (f.tier>=0 && f.tier<7) {
                    constexpr int health[]={1,1,2,3,4,5,7}, damage[]={1,1,1,2,2,2,3};
                    t.health+=f.treated[2]*health[f.tier];
                    t.low+=f.treated[3]*damage[f.tier]; t.high+=f.treated[3]*damage[f.tier];
                }
            }
        }
        if (troop(f) && f.count && warcry) t.health=std::max(1,percent(t.health,90));
        if (commanded && i<=10 && f.count) {
            if ((f.unit==147 && passive(o,1)) || (f.unit==146 && passive(o,6)))
                t.health+=percent(o.level*15,o.traits[6]);
            if (f.unit==146 && passive(o,6)) {
                int n=percent(o.level/9+1,o.traits[6]); t.low+=n; t.high+=n;
            }
        }
        if (troop(f) && f.count && peace) {
            if (t.health>3) t.health=std::max(1,percent(t.health,rate));
            if (t.low>2) t.low=std::max(1,percent(t.low,rate));
            if (t.high>3) t.high=std::max(t.low,percent(t.high,rate));
        }
        if (commanded && e.defenderHuman && o.faction==8 && o.magic && f.unit==182+9*side)
            t.casts=std::max(0,t.casts-o.magic+1);
        if ((e.ai[side] || !led) && officer(f.unit)) t.casts=0;
        if (!troop(f)) continue;
        if (battle && f.count) t.health+=5;
        if (i<=10 && f.count && t.speed>1 && (!slowest || t.speed<slowest->speed)) slowest=&t;
        if (led && h.worn[100]) {++t.low; ++t.high;}
    }
    if (warcry) tell(r.notes,b.text.advanced_classes.battle.warCry(e.names[enemy]));
    if (peace) tell(r.notes,b.text.advanced_classes.battle.astralSpirit(100-rate));
    if (!led) return;
    if (tent) {
        int64_t n=total/50+skillAt(h.career.skills[27],100,250,400,600,1000);
        if (v[7]) n=(n+gradeValue(v[7],300,600,1000))*gradeValue(v[7],110,115,125)/100;
        if (e.aided[side] && passive(o,1)) n+=percent(o.level*30,o.traits[6]);
        r.budget[side]=amount(n);
    }
    if (hybrid(h,Hunter)) tell(r.notes,b.text.advanced_classes.battle.firstShot(e.names[side]));
    if (complete(Light)) enchant(r,3,side,41,50,1);
    if (complete(Basilisk)) {enchant(r,3,enemy,71,2,1); label(r.sound,"POISON.wav");}
    if (complete(Dark)) enchant(r,3,enemy,42,50,1);
    if (complete(Veil)) enchant(r,3,side,b.roll(30,33),50,1);
    if (complete(Pegasus) && slowest) slowest->speed+=5;
}

void machineBuffs(const Book& b,const BattleStage& e,BattleStageResult& r,int side)
{
    const auto& h=e.leaders[side];
    auto v=e.plans[side].levels;
    int rate=output(h,e.plans[side]).efficiency;
    for (int i=0;i<21;++i) {
        int at=side*21+i;
        const auto& f=e.stacks[at]; auto& t=r.stacks[at];
        if (f.unit<0) continue;
        if (machine(f.unit)) t.health=percent(t.health,rate);
        if (h.worn[50] && i<=10 && f.hex==20+10*side) amplify(t,115);
        if (v[9] && machine(f.unit)) {
            t.defense+=gradeValue(v[9],5,10,20); t.health+=gradeValue(v[9],250,500,1000);
        }
        if (h.worn[5] && v[5] && !oneOf(f.unit,{145,147,148,149})) {
            if (v[5]==3) t.low+=3;
            t.high+=v[5];
        }
        if (h.worn[6] && v[20] && f.living) t.health=std::max(t.health+1,percent(t.health,100+5*v[20]));
    }
    if (v[21]) {
        int pick=v[21]==3?0:b.roll(27,29);
        for (int id=27;id<=29;++id) {
            if (v[21]==3 || (v[21]==1)==(id==pick)) enchant(r,1,side,id,99,3,id==29?33:66);
            if (v[21]==3) enchant(r,2,side,id,1,3,id==29?33:66);
        }
    }
    if (v[23]==3)
        for (int i=18*side;i<18*side+18;++i) if (e.beside[i]>=0) r.auras[i]={rate/25,20};
}

void stage(const Book& b,const BattleStage& e,BattleStageResult& r)
{
    for (int side:{0,1}) {
        if (e.stage==4) {
            firstRound(b,e,r,side);
            continue;
        }
        if (!e.present[side]) {
            if (e.stage==0 && e.present[1-side]) {
                auto w=e.leaders[1-side].worn;
                int slow=w[164]+w[169]+w[168];
                for (int i=side*21;i<side*21+21;++i)
                    if (troop(e.stacks[i])) r.stacks[i].speed-=std::clamp(r.stacks[i].speed-3,0,slow);
            }
            continue;
        }
        switch (e.stage) {
        case 0: field(b,e,r,side); break;
        case 1: {
            const auto& seen=e.foresight[side];
            if (seen.spell>0 && e.shown && e.leaders[side].human) {
                auto& dialog=r.dialogs[side];
                label(dialog.text,b.text.advanced_classes.magic.vision(str::hero{e.names[side]},
                    str::spell{b.name(thingSpell,seen.spell)},num::bonus{seen.power}));
                dialog.picture=9; dialog.item=seen.spell;
            }
            break;
        }
        case 2: case 6: deployment(b,e,r,side,e.stage==6); break;
        case 3: siege(e,r,side); break;
        case 5: machineBuffs(b,e,r,side); break;
        }
    }
}
