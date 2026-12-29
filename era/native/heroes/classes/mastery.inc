template<size_t N,size_t M> void tell(char (&rows)[N][M],const string& text)
{
    for (auto& row:rows) if (!row[0]) {label(row,text); return;}
}
template<size_t N> void show(int (&pictures)[N],int effect)
{
    for (int& picture:pictures) if (!picture) {picture=effect; return;}
}

bool siegeUnit(int unit) {return unit>=145 && unit<=149;}
bool fireproof(int unit) {return oneOf(unit,{33,52,53,82,83,114,116,117,121,125,129,130,131,155,158,164,195});}

int capacity(int rank,int power,bool doubled)
{
    return (rank==5?power*15+150:power*10+100)*(doubled?2:1);
}

int flames(const int* skills,int power,bool orb,int upgrade)
{
    int rank=skills[14];
    int n=percent(power*15+50*(1+std::min(3,rank)),rank==5?125:rank==4?115:100)+50*upgrade;
    n=percent(n,100+10*skills[25]);
    return orb?percent(n,125):n;
}

void ward(const Book& b,const BattleDamage& e,BattleDamageResult& r)
{
    const auto& d=e.hit.impact.target;
    if (e.hit.battle.quick || e.hit.spell<10 || r.damage<=0 || d.stack.side<0 || d.summoned ||
        (e.targetMark&cell::magicWard)) return;
    const auto& team=e.hit.teams[d.stack.side];
    int rank=team.career.skills[17];
    if (team.leader.hero<0 || rank<4) return;
    int taken=std::min(r.damage,capacity(rank,team.power,spellLeader(team).worn[39]));
    if (taken<=0) return;
    r.targetMark={1,e.targetMark|cell::magicWard};
    r.damage-=taken;
    label(r.cue.message,b.text.advanced_classes.magic.spellWard(taken));
    label(r.cue.sound,"CRUSDFND.wav");
}

void reflection(const Book& b,const DamageContext& hit,BattleDamageResult& r)
{
    auto& a=hit.impact.source.stack;
    auto& d=hit.impact.target.stack;
    if (a.side<0 || d.controller<0) return;
    const auto& shield=hit.teams[a.side];
    const auto& foe=hit.teams[d.controller];
    int n=hit.base/5;
    if (hit.school.cast && shield.leader.hero>=0)
        n+=flames(shield.career.skills,shield.power,spellLeader(shield).worn[81],enabled(b,SpellTrainer)?hit.school.upgrade:0);
    if (foe.leader.hero>=0) {
        auto h=spellLeader(foe);
        int resist=rankValue(26,h.career.skills[26]);
        if (!officer(d.unit)) n=percent(n,100-resist);
        if (chance(b,resist+10*h.worn[57]+15*h.worn[58]+20*h.worn[59])) n=0;
        n=protectedDamage(n,h);
        if (officer(d.unit)) n=percent(n,100-officerProtection(foe.officer,h.career.skills[skill::resistance]));
    }
    r.damage=std::max(1,hit.school.guarded?n/2:n);
}

void crush(const Book& b,const BattleStrike& e,BattleStrikeResult& r)
{
    int side=e.impact.source.stack.side;
    if (!e.slayer || side<0) return;
    const auto& h=e.teams[side]; const auto& d=e.impact.target.stack;
    int rank=h.career.skills[14];
    if (rank<4 || e.impact.target.tier<6 || d.count<=0 || !chance(b,h.power/2+(rank==5?30:20))) return;
    int kind=b.roll(0,6);
    auto& out=r.target;
    if (oneOf(kind,{0,3,4,6})) out.attack=-std::clamp(d.attack-1,0,5);
    if (oneOf(kind,{1,3,5,6})) out.defense=-std::clamp(d.defense-1,0,5);
    if (kind==2 || kind>=4) out.speed=-std::clamp(d.speed-1,0,3);
    if (!out.attack && !out.defense && !out.speed) return;
    label(out.cue.message,b.text.advanced_classes.battle.crushingBlow(e.impact.target.name));
    label(out.cue.sound,"DWRFDFND.wav"); out.cue.effect=14; out.cue.delay=100;
}

// React after the primary hit calculation. Per-round and per-battle casts
// distinguish spells from a hero from a creature's innate enchantments.
void reaction(const Book& b,const BattleDamage& event,BattleDamageResult& result)
{
    const auto& text=b.text.advanced_classes.battle;
    const auto& hit=event.hit; const auto& impact=hit.impact;
    const auto& a=impact.source.stack; const auto& d=impact.target.stack;
    if (a.side<0 || d.side<0 || hit.battle.controller<0 || impact.kind==5) return;
    const auto& p=hit.physical; const auto& e=p.reaction;
    auto& fx=result.physical; auto& r=fx.reaction;
    auto actor=p.source.turns,victim=p.target.turns;
    const auto& cast=e.casts[a.side]; const auto& other=e.casts[1-a.side]; const auto& against=e.casts[d.side];
    const auto& own=hit.teams[a.side]; const auto& foe=hit.teams[d.side];
    auto skill=[](const DamageTeam& team,int id){return team.leader.hero>=0?team.career.skills[id]:0;};
    int air=skill(own,15), water=skill(own,16), earth=skill(own,17);
    int fireGuard=skill(foe,14), earthGuard=skill(foe,17), airGuard=skill(foe,15), waterGuard=skill(foe,16);
    bool direct=impact.direct && impact.source.active && p.aimed;
    bool reply=oneOf(impact.role,{2,3}), plain=impact.kind<=2;
    bool melee=oneOf(impact.kind,{0,2}), shot=oneOf(impact.kind,{1,3,4});
    bool order=p.order!=0, visible=!hit.battle.quick;
    int mark=event.targetMark;
    int& n=result.damage;
    auto avoid=[&](){
        n=0; result.stop=1;
        tell(fx.sounds,"AIRSHELD.wav"); tell(fx.notes,text.airShield());
    };
    if (visible && plain) {
        if (order && other.battle[50] && actor[50] && earthGuard>=4 && impact.target.tier>impact.source.tier) {
            int after=percent(n,100-5*(impact.target.tier-impact.source.tier));
            if (after) n=after;
        }
        if (victim[47] && air>=4) n=amount(n+int64_t(a.count)*e.rays*(air==5?2:1));
        if (against.battle[46] && victim[46] && earthGuard>=4) {
            if (mark&cell::stoneHit) {
                ++fx.defense; tell(fx.sounds,"SHIELD.wav"); show(fx.shown,54);
            }
            mark^=cell::stoneHit;
        }
        if (order && cast.battle[48] && actor[48] && water>=4 && impact.target.undead)
            n=percent(n,std::min(125,own.power*2/5+(water==5?105:100)));
        if (e.weakRounds>0 && actor[45] && waterGuard>=4 && n>0) n=std::max(1,percent(n,100-4*e.weakRounds));
        if (other.battle[27] && victim[27] && !(mark&cell::physicalWard) && !impact.target.summoned && earthGuard>=4) {
            int blocked=std::min(n,capacity(earthGuard,foe.power,spellLeader(foe).worn[39]));
            n-=blocked;
            if (!n) result.stop=1;
            tell(fx.notes,text.shield(blocked));
            tell(fx.sounds,"CRUSDFND.wav"); mark|=cell::physicalWard;
        }
        if (other.battle[42] && actor[42] && fireGuard>=4) {
            int count=1;
            for (int i:{45,47,50,52,54,61,62}) if (actor[i]) ++count;
            n=percent(n,100-5*count);
        }
        if (other.battle[52] && actor[52] && fireGuard>=4 && chance(b,25)) {
            bool grand=fireGuard==5;
            n-=percent(n,std::min(grand?60:50,foe.power/2+(grand?25:20)));
            tell(fx.sounds,"MISFORT.wav"); r.sourceShown=48;
        }
        if (order && cast.battle[51] && actor[51] && air>=4 && !siegeUnit(a.unit) && !siegeUnit(d.unit) &&
            e.vulnerable && chance(b,own.power/2+(air==5?30:20))) {
            int kind=b.roll(1,4);
            int loss=kind==1?std::clamp(d.attack-1,0,4):kind==2?std::clamp(d.defense-1,0,4):
                kind==3?d.speed>3:impact.target.low>1;
            if (loss) {
                r.steal=kind; r.stolen=loss;
                const auto& stolen=kind==1?text.stealAttack:kind==2?text.stealDefense:
                    kind==3?text.stealSpeed:text.stealDamage;
                tell(fx.notes,stolen(loss));
                tell(fx.sounds,"MAGCHDRN.wav");
            }
        }
    }
    if (visible && direct && !reply && a.controller==hit.battle.controller && a.side!=a.controller &&
        actor[60]>0 && ((p.order==1 && melee) || (p.order==2 && shot))) {
        const auto& h=hit.teams[a.controller];
        int rank=skill(h,15);
        if (rank>=4) fx.blind=chance(b,h.power+(rank==5?40:20));
    }
    if (e.pool>0 && !impact.kind && own.leader.hero>=0) {
        r.leech=1;
        int rate=own.power+(n>=e.pool && earth==5?15:0);
        r.healing=std::min({std::max(0,impact.source.maximum-impact.source.hp),e.pool,percent(n,rate)});
        if (r.healing) {
            tell(fx.notes,text.animateDrain(r.healing));
            tell(fx.sounds,"ANIMDEAD.wav"); r.healingShown=74;
        }
    }
    if (visible) {
        if (plain && order && cast.battle[49] && actor[49] && water>=4 && e.mirth) {
            n=percent(n,own.power/2+(water==5?110:100));
            r.mirth=1;
        }
        if (melee && e.flame && e.aim.side>=0 && !e.crowded) {
            const auto& team=hit.teams[e.aim.side];
            int rank=skill(team,14);
            if (rank>=4 && chance(b,std::min(rank==5?65:50,team.power/2+(rank==5?20:10)))) r.fire=team.power;
        }
        if (shot && p.order==2 && against.battle[28] && victim[28] && airGuard>=4 &&
            chance(b,foe.power/10+(airGuard==5?8:5))) avoid();
    }
    if (plain && cast.round[41] && e.blessed && actor[41] && own.leader.hero>=0 && own.mana>0) {
        n=amount(int64_t(n)+own.mana); r.blessed=1;
    }
    if (shot && p.order==2 && air>=4 && actor[44] && e.precise) {
        show(fx.shown,53); r.precise=1;
        r.splash=percent(n,own.power/5+20);
    }
    if (reply && direct && melee) {
        if (p.order==1 && victim[56] && fireGuard>=4 && chance(b,foe.power/5+(fireGuard==5?30:20))) avoid();
        if (cast.battle[58] && air>=4 && actor[58] && p.source.rank[58]>=3)
            n=percent(n,own.power/3+(air==5?120:110));
    }
    if (melee && !impact.ranged) r.reflection={1,std::min(n,impact.target.hp)};
    if (plain && order) {
        if (against.earth) n=percent(n,95);
        if (cast.water) n=percent(n,105);
    }
    if (mark!=event.targetMark) result.targetMark={1,mark};
}

void damage(const Book& b,const BattleDamage& e,BattleDamageResult& r)
{
    switch (e.hit.step) {
    case 4: ward(b,e,r); break;
    case 5: r.damage=spellHit(b,e.hit,r.damage,&r); break;
    case 10: reflection(b,e.hit,r); break;
    case 11:
        r.damage=amount(int64_t(r.damage)+e.hit.school.accumulated);
        label(r.cue.message,b.text.advanced_classes.magic.burningDamage(r.damage));
        break;
    case 13: reaction(b,e,r); break;
    case 14: machineDamage(b,e,r); break;
    }
}
