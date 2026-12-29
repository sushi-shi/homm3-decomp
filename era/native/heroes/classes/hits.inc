Odds physicalCritical(const Adventurer& h)
{
    int p=0,n=120;
    if (h.career.path&Warrior) p=h.career.level==5?20:h.career.level>=4?10:0;
    if (sets[Soldier].count(h.worn)==3) {p+=h.victories[0]/3; n+=h.victories[0]/3;}
    p+=5*h.worn[7]+3*h.worn[48]+3*h.worn[46]+5*(sets[Fortune].count(h.worn)>=3);
    if (sets[Light].count(h.worn)>=4) {p+=5; n+=10;}
    if (sets[Dark].count(h.worn)>=4) n+=10;
    if (sets[Dragon].count(h.worn)>=4) p+=5;
    if (sets[Dragon].count(h.worn)>=5) n+=20;
    return {p+h.discoveries[4],n+h.discoveries[5]};
}

bool mastery(const Officer& o,int path) {return (o.path==path && o.master) || o.inherited==path;}
bool gift(int unit,const Officer& o,int town) {return (unit-174)%9==town || (o.second&(1<<town));}

void weigh(const Book& b,const Hit& e,HitResult& r)
{
    const auto& a=e.attacker; const auto& d=e.target;
    const auto& x=e.sides[a.side]; const auto& y=e.sides[d.side];
    const auto& holder=e.sides[a.control];
    int& n=r.damage;
    if (!e.preview && n>1 && y.present && y.hardened && y.leader.worn[154]) {
        show(r.shown,86); r.hardened=1;
        tell(r.notes,b.text.advanced_classes.battle.hardenedShield());
        n/=2;
    }
    if (n && y.present && y.leader.worn[147] && d.tier==0) n=std::max(1,n-e.constant/2);
    if (n && holder.present) {
        if (holder.leader.worn[148] && d.health>=500) n=amount(int64_t(n)+e.constant/4);
        if (holder.leader.worn[153] && d.dragon) n=amount(int64_t(n)+e.constant/4);
    }
    if (!x.present) return;
    if (a.unit==146 && e.shooting) n=percent(n,x.efficiency);
    const auto& o=x.officer; const auto& h=x.leader;
    int k=o.kills;
    if (officer(a.unit)) {
        if ((o.path==11 && d.tier>=6) || (o.path==21 && !d.living)) n=percent(n,110+2*k);
        if (o.path==12) {
            int share=std::min(50,7+k/7);
            n=amount(n+int64_t(d.count)*d.health*share/(d.health>5000?200:100));
        }
        if (o.path==27) n=percent(n,100+x.distance*std::min(5,k/50+1));
    }
    int64_t extra=0;
    if (!e.shooting && e.bloodlust && a.turns[43]>0)
        extra+=(50+int64_t(d.count)*d.health/50+o.magic*o.level*3)*o.traits[5]/100;
    if (h.career.path==Explorer && h.career.level==5) extra+=a.count;
    if (e.shooting) {
        if (h.worn[60]) extra+=4*h.level;
    } else {
        if (d.living && h.worn[8]) extra+=2*h.level+25;
        if (d.undead && h.worn[9]) extra+=2*h.level+30;
    }
    int pieces=sets[Devil].count(h.worn);
    n=amount(n+extra+(pieces>=3?50:0)+(pieces>=4?100:0));
}

void impact(const Book& b,const Hit& e,HitResult& r)
{
    const auto& a=e.attacker; const auto& d=e.target;
    const auto& x=e.sides[a.side]; const auto& y=e.sides[d.side];
    const auto& z=e.sides[e.acting]; const auto& holder=e.sides[a.control];
    const auto& h=x.leader; const auto& o=x.officer;
    int& n=r.damage;
    bool usual=e.kind<=2, fought=e.action!=0, attack=e.action==1, chief=officer(a.unit);
    auto block=[&](){n=0; r.blocked=1;};
    auto absorb=[&](int count){
        if (count>=n) {tell(r.sounds,"CRUSDFND.wav"); block();}
        else n-=count;
    };
    auto cast=[&](int id,int turns){
        for (auto& effect:r.casts) if (!effect.turns) {effect={id,turns,3}; return;}
    };
    if (e.luck==-1) n=std::max(1,n/2);
    else if (e.luck>0) n=percent(n,e.luck);
    if (e.kind==5) {
        if (fought && z.present) r.dealt=std::min(n,d.life);
        return;
    }
    if (usual && e.kind!=1 && attack && e.answer && y.present &&
            (y.leader.career.path&Warrior) && y.leader.career.level==5) {
        n/=2; tell(r.sounds,"CRUSDFND.wav");
    }
    if (usual && attack && x.present) {
        auto odds=physicalCritical(h);
        if (chance(b,odds.chance)) {
            int extra=percent(n,odds.power)-n;
            if (extra>0) {
                n+=extra; tell(r.sounds,"slayer.wav"); tell(r.notes,b.text.advanced_classes.battle.criticalHit(extra));
            }
        }
    }
    if (usual && fought && y.present && !d.summoned && y.leader.career.path==Druid && y.leader.career.level>=4)
        absorb(4*y.leader.level);
    if (usual && e.shield && d.turns[27]>0 && !d.summoned) {
        const auto& guard=y.officer;
        int shield=amount((50+int64_t(d.count)*d.health/100+guard.magic*guard.level*2)*guard.traits[5]/100);
        absorb(shield); r.shield=1;
    }
    if (usual && e.kind!=1 && e.bloodlust && a.turns[43]>0 && x.present) r.bloodlust=1;
    int dealt=std::min(n,d.life);
    if (usual && fought && chief && x.present) {
        if (z.present && gift(a.unit,z.officer,2)) {
            int level=z.officer.level;
            int gain=percent(level>=50?6:level>=35?4:level>=20?3:2,z.officer.traits[6]);
            r.mana=std::max(0,std::min(gain,z.maximum-z.mana));
        }
        if (gift(a.unit,o,5) && dealt && x.gold<1000000) {
            int gold=percent(dealt,80);
            if (e.kind==2) gold=percent(gold,80);
            r.gold=std::min(1000000-x.gold,percent(gold,o.traits[6]));
        }
        if (gift(a.unit,o,0) && dealt && x.experience<10000000) {
            int base=e.action==2?dealt/2:dealt;
            r.experience=amount(int64_t(base)*(200+5*o.level)*o.traits[6]/10000,10000000-x.experience);
        }
    }
    if (e.kind==3 && !e.aimed && e.acting==d.side) r.blocked=1;
    if (fought && z.present) r.dealt=dealt;
    if (usual && fought && y.present && !d.summoned && y.leader.worn[163]) absorb(50);
    if (usual && fought && x.present && !e.quick) {
        if (h.worn[102] && !d.undead && d.turns[42]<3 && chance(b,20)) {
            cast(42,2); show(r.shown,40); tell(r.sounds,"CURSE.wav");
        }
        if (h.worn[105] && !d.steadfast && b.roll(0,e.action==2?180:130)<=6) {
            cast(60,1); show(r.shown,21); tell(r.sounds,"HYPNOTIZ.wav");
        }
    }
    if (y.present && !officer(d.unit) && !siegeUnit(d.unit) && !d.summoned) {
        auto w=y.leader.worn;
        if (e.action==2 && oneOf(e.kind,{1,3,4}) && w[31]) absorb(2*y.leader.level+5);
        if (attack && !e.kind && w[25]) absorb(2*y.leader.level);
        if (attack && !e.kind && w[16] && n>1 && chance(b,8)) { n/=2; tell(r.sounds,"CRUSDFND.wav"); }
    }
    if (!e.kind && attack && !e.quick && x.present && !d.fireproof && !fireproof(d.unit)) {
        int pieces=sets[Dragon].count(h.worn);
        if (!d.turns[31] && h.worn[38] && chance(b,50)) {
            int fire=b.roll(5,105)+2*h.level+(pieces>=4?50:0)+(pieces>=5?100:0);
            n=amount(int64_t(n)+fire*(h.worn[81]?2:1));
        }
        if ((!d.turns[31] || d.rank[31]!=3) && pieces==6 && n>=4) {
            r.burn=n/4; cast(21,e.first?2:1);
        }
    }
    if (usual && fought && y.present) {
        auto w=y.leader.worn;
        if (chance(b,w[97] && w[69] && w[99]?10:3*(w[97]+w[69]))) {
            tell(r.sounds,"AIRSHELD.wav"); block(); tell(r.notes,b.text.advanced_classes.battle.dodge());
        }
    }
    if (oneOf(e.kind,{0,2}) && n>0 && d.living && !oneOf(a.unit,{63,159,154})) {
        auto w=holder.leader.worn;
        int rate=holder.present && w[55]?(w[54] && w[56]?5:1):0;
        if (chief && x.present && o.path==19) rate+=25;
        r.drain=percent(n,rate);
    }
    if (e.kind==2 && chief && !e.aimed) {
        int rate=holder.present && holder.leader.hero==105?2*holder.leader.level+73:50;
        int scaled=percent(n,rate);
        if (scaled) n=scaled;
    }
    if (usual && fought && chief && x.present) {
        if (mastery(o,3) && chance(b,50)) {
            int cut=b.roll(1,2);
            r.speed=-std::clamp(d.speed-3,0,cut); r.attack=-std::clamp(d.attack-1,0,cut);
        }
        if (o.path==17 && n>0 && chance(b,x.chance)) {
            int resource=b.roll(0,5);
            r.goods[resource]=percent(b.roll(1,2)+o.master,100+o.kills);
            r.chance=std::max(20,x.chance-10);
            tell(r.notes,b.text.advanced_classes.battle.prospector());
        }
    }
}

void finishHit(const Book& b,const Hit& e,HitResult& r)
{
    const auto& a=e.attacker; const auto& d=e.target;
    const auto& x=e.sides[a.side]; const auto& y=e.sides[d.side];
    bool chief=officer(a.unit), target=officer(d.unit);
    int& n=r.damage;
    r.blocked=e.blocked;
    if (e.kind>2) return;
    if (e.action && target && e.block) {
        int bonus=y.present && y.leader.hero==36?y.leader.level/2:0;
        if (chance(b,30+bonus)) {
            n=percent(n,std::max(5,50-bonus)); tell(r.sounds,"CRUSDFND.wav"); show(r.shown,84);
        }
    }
    if (e.action && target && y.present && a.tier>=6 && y.officer.path==11 && y.officer.master) n/=2;
    r.spent=e.kind==1 && e.action==2 && chief && x.present && x.officer.path==12;
    if (e.answer && e.kind!=1 && e.action==1 && chief && x.present && x.officer.path==13)
        n=percent(n,105+x.officer.kills);
    if (e.action && e.guard>0) {
        n=std::min(e.guard,percent(n,std::max(10,95-y.officer.kills/4)));
        if (n==e.guard && e.saver && y.officer.master) {
            r.saved=1; --n; tell(r.notes,b.text.advanced_classes.battle.avengerSurvives());
        }
        r.transfer=n; n=1;
        label(r.absorbed,b.text.advanced_classes.battle.avengerDamage(r.transfer));
    }
    if (e.action && target && y.present && y.officer.path==7 && chance(b,dodge(d.speed))) {
        tell(r.sounds,"AIRSHELD.wav"); n=0; r.blocked=1;
    }
    if (e.kind==1 && e.action==2 && !e.answer && chief && x.present && x.officer.path==18 && n) {
        r.cloud=1; r.splash=percent(n/2,110+x.officer.kills);
    }
}

void hit(const Book& b,const Hit& e,HitResult& r)
{
    if (!e.part) weigh(b,e,r);
    else if (!e.preview) {
        if (e.part==1) impact(b,e,r);
        else finishHit(b,e,r);
    }
}

void hitStart(const Book& b,const HitStart& e,HitStartResult& r)
{
    const auto& a=e.actor; const auto& d=e.target; const auto& x=e.side; const auto& o=x.officer;
    if (!x.present) return;
    bool chief=officer(a.unit);
    if (!e.quick && oneOf(e.action,{3,4})) {
        if (chief) {
            int path=e.action==3?1:2;
            if ((mastery(o,path) || o.inherited==7) && b.roll(0,2)==1) ++r.strikes;
            if (oneOf(o.path,{11,21}) && chance(b,25)) ++r.strikes;
            if (o.path==17) ++r.strikes;
            if (o.master && oneOf(o.path,{7,17,27})) ++r.strikes;
        }
        if ((a.unit==146 || !siegeUnit(a.unit)) && sets[Devil].count(x.leader.worn)==5 && chance(b,25)) ++r.strikes;
    }
    if (!chief) return;
    if (e.action==3 && e.aimed && gift(a.unit,o,3) && !d.steadfast && !d.turns[34] && d.rank[34]<=0) {
        r.charmLimit=amount((int64_t(a.health)+75*o.level)*o.traits[6]/100);
        if (int64_t(d.count)*d.health<r.charmLimit) {
            r.charm=1; label(r.note,b.text.advanced_classes.battle.charm(str::source{e.name},str::target{e.foe}));
        }
    }
    if (e.action==5) {
        if (e.aimed && (a.unit-174)%9==0 && d.count<d.initial && d.tier>=0 && d.tier<7) {
            constexpr int rates[]={85,82,80,78,75,65,45};
            if (chance(b,rates[d.tier]+(o.traits[5]-100)/4)) r.resurrect=7-d.tier;
        }
        if (o.path) r.teach=chance(b,50);
    }
    if (o.path==27 && oneOf(e.action,{1,3})) r.distance=std::max(0,e.distance-(e.action==3));
}

void hitOver(const Book& b,const HitOver& e,HitOverResult& r)
{
    if (e.before>e.after) {
        for (int id:{57,56}) {
            int choices[8]={};
            for (int i=0;i<8;++i) choices[i]=e.bones[i].unit==id && e.bones[i].room>0;
            int slot=weighted(b,choices,8);
            if (slot<0) continue;
            int lost=(e.before-e.after)/(e.shooting?10:5);
            r.slot=slot; r.raised=std::clamp(percent(lost,e.passive),1,e.bones[slot].room);
            label(r.note,b.text.advanced_classes.battle.soulEater(r.raised));
            break;
        }
    }
    if (!officer(e.acting.unit) || !e.side.present) return;
    const auto& o=e.side.officer;
    if (o.path==26) {
        if (e.trophy && o.master && e.acting.count>0) {
            r.cheer=1; label(r.victory,b.text.advanced_classes.battle.generalVictory());
        }
        if (oneOf(e.action,{1,2,3})) r.fear=chance(b,o.kills/10+20);
    }
    r.again=o.path==16 && o.master && e.ready && e.action!=0 && e.action!=2;
}

void hitPrize(const Book& b,const HitPrize& e,HitPrizeResult& r)
{
    if (e.gold) label(r.gold,b.text.advanced_classes.battle.bruteGold(e.gold));
    if (e.experience) label(r.experience,b.text.advanced_classes.battle.paladinExperience(e.experience));
}

// Select among actual unoccupied neighbors. A mounted or two-hex
// reinforcement needs both cells available in its direction.
bool reinforce(const Book& b,const BattleFormation& board,BattleArrival& r,int unit,int strength)
{
    if (!board.room) return false;
    bool wide=(unit>=66 && unit<=69) || unit==146 || unit==147;
    int choices[6]={};
    for (int i=0;i<6;++i) {
        const auto& spot=board.spaces[i];
        choices[i]=spot.hex>=0 && spot.hex<=186 && spot.open && (!wide || spot.wide);
    }
    int spot=weighted(b,choices,6);
    if (spot<0) return false;
    int n=std::clamp(strength,0,INT_MAX/20);
    r.unit=unit; r.count=1; r.hex=board.spaces[spot].hex;
    r.health=n*10; r.attack=r.defense=n*(machine(unit)?10:5);
    if (!machine(unit)) {r.damage=n*20; r.bonus=20;}
    return true;
}

void officerAction(const Book& b,const BattleAction& e,BattleActionResult& r)
{
    if (!e.options.commander || e.battle.placement || e.actor.side<0) return;
    auto old=e.actor.side?e.right:e.left; auto edits=e.actor.side?r.right:r.left;
    const auto& o=e.options.officer;
    auto& support=r.support;
    int hp=e.actor.health;
    if (e.stage==8) {
        edits[cell::shots]={1,o.path==22?o.kills/50+(o.master?2:1):0};
        edits[cell::machineCalled]=edits[cell::regenerated]=edits[cell::extraTurn]={1,0};
        if (!e.battle.round) {
            edits[cell::summons]={1,o.path==28?o.kills/10+3:0};
            edits[cell::machines]={1,o.path==15?o.kills/40+1:0};
        }
        if (o.path==12 && e.actor.count>0) support.reload=1;
        if (e.battle.round>0 && !old[cell::risen] && mastery(o,8) && e.options.revivable && hp>=4) {
            support.revive=hp/4; edits[cell::risen]={1,1};
            label(support.cue.message,b.text.advanced_classes.battle.commanderRises());
            label(support.cue.sound,"Resurect.wav");
        }
    } else if (e.stage==9 && !e.battle.quick && e.actor.count>0) {
        if (e.options.heals && !old[cell::regenerated] && e.actor.wound>0) {
            int heal=o.hero==4?percent(hp,o.level/2+5)+20:percent(hp,5)+50;
            support.heal=std::min(e.actor.wound,heal);
            support.cue.effect=39; support.cue.delay=100;
            label(support.cue.sound,"Cure.wav");
            label(support.cue.message,b.text.advanced_classes.battle.commanderHeals(support.heal));
            edits[cell::regenerated]={1,1};
        }
        if (o.path==15 && old[cell::machines]>0 && !old[cell::machineCalled] &&
            reinforce(b,e.options.formation,support.arrival,b.roll(146,148),o.master?100+o.kills:0)) {
            edits[cell::machines]={1,old[cell::machines]-1};
            edits[cell::machineCalled]={1,1};
        }
    }
}

void action(const Book& b,const BattleAction& e,BattleActionResult& r)
{
    officerAction(b,e,r);
    machineOrder(b,e,r);
}

void weaken(const Book& b,StrikeChange& r,const BattleActor& target,int kind,int cut,int slow,int floor)
{
    const auto& t=target.stack;
    if (oneOf(kind,{0,3,4,6})) r.attack=-std::clamp(t.attack-1,0,cut);
    if (oneOf(kind,{1,3,5,6})) r.defense=-std::clamp(t.defense-1,0,cut);
    if (kind==2 || kind>=4) r.speed=-std::clamp(t.speed-floor,0,slow);
    if (r.attack || r.defense || r.speed) {
        label(r.cue.message,b.text.advanced_classes.battle.weaken(str::target{target.name},
            num::attack{-r.attack},num::defense{-r.defense},num::speed{-r.speed}));
        label(r.cue.sound,"DWRFDFND.wav"); r.cue.effect=14; r.cue.delay=100;
    }
}

// Each continuation runs against a new snapshot. A nested burst, drain
// or counterattack can change the participants before the next effect.
void strike(const Book& b,const BattleStrike& e,BattleStrikeResult& r)
{
    const auto& a=e.impact.source.stack; const auto& d=e.impact.target.stack;
    if (e.stage!=1 || a.side<0) return;
    const auto& team=e.teams[a.side]; const auto& o=team.officer;
    auto old=a.side?e.right:e.left; auto edits=a.side?r.right:r.left;
    bool chief=officer(a.unit) && team.leader.hero>=0, shot=e.impact.ranged!=0;
    enum Phase { club, burst, learn, answer, shaman, weapon, slayer, summonUndead };
    switch (e.step) {
    case club: {
        if (!shot && e.impact.source.active && team.leader.hero>=0 && d.count>1 && e.impact.target.living && !e.impact.target.acted) {
            auto h=spellLeader(team);
            if (h.worn[10] && chance(b,sets[Basilisk].count(h.worn)==4?12:6)) {
                r.target.endTurn=r.target.clearAnswers=1;
                r.target.cue.effect=49; r.target.cue.delay=100;
                label(r.target.cue.sound,"wood vs metal01l.wav");
            }
        }
        if (!shot && chief && a.count>0 && d.count>0 && (o.path==9 || o.inherited==9)) {
            r.quote=o.master?22:21; r.resume=burst;
        } else r.resume=chief?learn:answer;
        break;
    }
    case burst: {
        const auto& q=e.quote;
        if (q.spell && e.impact.source.hp && e.impact.target.hp) {
            int rate=share(spellLeader(team),q.spell,q.power,enabled(b,SpellTrainer)?q.upgrade:0);
            if (std::count(std::begin(team.leader.worn),std::end(team.leader.worn),81)==1) rate+=25;
            int extra=percent(percent(5*team.power,rate),o.traits[5])-(q.spell==22?90:60);
            int n=amount(int64_t(q.factor)*3+std::clamp(extra,0,INT_MAX/2));
            if (n) r.area={q.spell,n,3,1};
        }
        r.resume=learn;
        break;
    }
    case learn:
        // A capped Fire Mage may still have an unclaimed promotion.
        r.study=chief && e.fired && (o.kills<o.maximum || (o.path==9 && o.kills>=30)) && !b.roll(0,2);
        if (chief && a.count>0 && o.path!=9) r.credit=std::min(4,e.kills);
        r.resume=answer;
        break;
    case answer:
        if (shot) {
            if (chief && !e.battle.quick && o.path==22 && old[cell::shots]>0) {
                edits[cell::shots]={1,old[cell::shots]-1};
                r.follow=2;
            }
        } else {
            if (e.drain && a.count>0 && a.health>0) {
                int gain=amount(int64_t(std::max(0,a.initial-a.count))*a.health+a.wound,e.drain);
                if (gain) {
                    r.source.restore=gain;
                    auto& cue=r.source.cue;
                    label(cue.message,b.text.advanced_classes.battle.lifeDrain(
                        str::source{e.impact.source.name},num::health{gain}));
                    label(cue.sound,"DRAINLIF.wav"); cue.effect=74; cue.delay=100;
                }
            }
            if (e.impact.role==2 && !e.battle.quick && chief && o.path==13 && o.master && e.fresh && chance(b,50))
                r.follow=1;
        }
        r.resume=chief && gift(a.unit,o,7)?shaman:weapon;
        break;
    case shaman:
        if (d.count>0 && chief && gift(a.unit,o,7) && (d.attack>1 || d.defense>1 || d.speed>3) &&
            chance(b,percent(o.level/2+40,o.traits[6]))) {
            int cut=2+thresholds(o.level,{30,45,55});
            weaken(b,r.target,e.impact.target,b.roll(0,6),cut,o.level>=25?2:1,1);
        }
        r.resume=weapon;
        break;
    case weapon:
        if (d.count>0 && a.controller>=0) {
            auto h=spellLeader(e.teams[a.controller]);
            if (h.hero>=0 && h.worn[shot?152:146] && chance(b,10)) weaken(b,r.target,e.impact.target,6,4,1,3);
        }
        if (e.slayer) r.resume=slayer;
        else if (chief && o.path==28) r.resume=summonUndead;
        break;
    case slayer:
        crush(b,e,r);
        if (chief && o.path==28) r.resume=summonUndead;
        break;
    case summonUndead: {
        if (e.battle.quick || !chief || o.path!=28 || !old[cell::summons] || e.formation.standing>=19) return;
        int tier=2+thresholds(o.kills,{21,31,41,51});
        int unit=o.master?b.roll(56,69):56+2*b.roll(0,tier);
        int level=team.leader.level;
        int power=20*e.impact.target.tier+(level>=50?2*level:level)+2*o.kills+e.impact.source.high/10+10*o.magic+o.traits[5];
        if (reinforce(b,e.formation,r.arrival,unit,power)) {
            edits[cell::summons]={1,old[cell::summons]-1}; edits[cell::strength]={1,power};
        }
        break;
    }
    }
}
