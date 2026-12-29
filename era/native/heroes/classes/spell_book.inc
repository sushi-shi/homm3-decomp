string lessonInfo(const SpellBook& e,int id)
{
    int key=trainingTrack(id), level=e.upgrade[key];
    if (key>=15 && key<=26) return "+"+to_string(level)+"% damage";
    if (!target(key,0)) return {};
    int next=target(key,level);
    return "Rank "+to_string(level)+(next ? " ("+to_string(e.progress[key])+"/"+to_string(next)+")" : " (max)");
}

void studyPages(const Book& b,const SpellBook& e,SpellBookResult& r)
{
    if (!enabled(b,SpellTrainer)) return;
    const auto lessons=potential(b,e.leader);
    const auto& text=b.text.advanced_classes.magic;
    label(r.pages[4],text.trainingLimit(num::quota{lessons.quota},num::chance{lessons.probability}));
    static constexpr int masks[]={2,8,1,4};
    static constexpr const char* names[]={"Fire","Earth","Air","Water"};
    for (int page=0;page<4;++page) {
        string lines=string("{")+names[page]+"}";
        for (int id=10;id<70;++id) {
            if (id!=trainingTrack(id) || school(id)!=masks[page]) continue;
            const auto info=lessonInfo(e,id);
            if (info.empty()) continue;
            lines+="\n"+(id==30?"Elemental protection":id==66?"Summoning":b.name(thingSpell,id))+"  "+info;
        }
        label(r.pages[page],lines);
    }
    label(r.pages[5],text.sharedRanks());
}

string castHelp(const Book& b,const SpellBook& e)
{
    auto& h=e.leader;
    auto& f=e.force;
    auto& p=e.power;
    auto odds=critical(h,nullptr,e.officer,e.week,false);
    const auto& words=b.text.advanced_classes.magic;
    string text=e.view==5 ? string(e.hint) : string(e.name);
    if (e.view==4) {
        int n=f.master+f.grand+f.tomes+f.week+f.expert+f.special;
        text+="\n"+(e.spent?words.castSpent(n):words.castReady(n));
        if (grandmage(h) && p.mana>=percent(p.maximum,95)) text+="\n"+words.channeling();
        if (p.foresight.spell>0)
            text+="\n"+words.foresight(str::spell{e.prophecy},num::bonus{p.foresight.power});
    }
    text+="\n"+words.criticalOdds(num::chance{odds.chance},num::damage{odds.power});
    return text+"\n"+(e.ward<0?words.noHostileSpell(piercing(h)):
        words.resistance(num::piercing{piercing(h)},num::resistance{e.ward}));
}

// Spell ranks index the four entries in the engine's table. The hero's
// actual school rank still controls Master and Grandmaster abilities.
void spellBook(const Book& b,const SpellBook& e,SpellBookResult& r)
{
    if (e.view==6) {studyPages(b,e,r); return;}
    if (e.view==4 || e.view==5) {label(r.pages[0],castHelp(b,e)); return;}
    if (e.view==1 || e.view==2) return;
    const auto& h=e.leader;
    static constexpr int surcharge[]={0,5,15,30,50,70,90,110,130,150,170};
    r.cost=h.career.skills[25]+surcharge[std::clamp(e.casts,0,10)];
    if (e.view==3 || b.has("remagic")) return;
    const auto& words=b.text.advanced_classes.magic;
    int sp=h.primary[2], ms=strength(b,h,e.officer,e.power.mana,e.power.maximum,e.week,e.area,e.boosted);
    for (int id=10;id<70;++id) {
        int grade=bestSchool(h,id,e.terrain), rank=std::min(3,grade);
        int upgrade=enabled(b,SpellTrainer)?e.upgrade[trainingTrack(id)]:0;
        int effect=e.effect[4*id+rank];
        string text="{"+b.name(thingSpell,id)+"}  "+(grade?rankName[grade]:"Untrained");
        if (bolt(id) || id==11 || id==13) {
            int plain=sp*spells[id].power+spells[id].effect[rank];
            r.rank[id]=rank;
            r.effect[id]=id==11?50*upgrade:id==13?35*upgrade:percent(plain,share(h,id,e.power,upgrade))-plain;
            text+="\n"+words.baseDamage(plain+r.effect[id]);
            if (grade>=4) {
                if (id==15) text+=" "+words.arrowPractice();
                else if (oneOf(id,{16,20})) text+=" "+words.slowTarget(grade-3);
                else if (oneOf(id,{18,23})) text+=" "+words.breakArmor(2*(grade-3));
                else if (oneOf(id,{21,22})) text+=" "+words.igniteTarget();
                else if (oneOf(id,{17,19,57})) text+=" "+words.shockTarget();
            }
        } else if (id>=66) {
            int total=spiritHealth(b,h,id,ms,upgrade);
            text+="\n"+(grade==5?words.summonUpgraded(total):words.summon(total));
        } else if (id>=37 && id<=39) {
            int power=id==37?spells[id].power:e.revive[id-38];
            if ((id==38 && sets[Light].count(h.worn)>=5) || (id==39 && sets[Dark].count(h.worn)>=5))
                power=percent(power,150);
            int life=sp*power+effect;
            if (h.spellSpecialty==id && id!=37) life+=20*(sp+h.level);
            if (id==37) {
                if (grade==5) life+=100;
                if (h.spellSpecialty==37) life*=h.level>=50?4:2;
            }
            text+="\n"+words.restore(life+lessonEffect(id)*upgrade);
        } else if (reduction(id) || id==36 || (id>=41 && id<=56) || id==58) {
            int value=effect+statBonus(h,id,ms)+specialtyEffect(h,id)+lessonEffect(id)*upgrade;
            if (reduction(id)) text+="\n"+words.reduction(num::strength{ms},num::reduction{100-value});
            else text+="\n"+words.effect(num::strength{ms},num::effect{value});
        } else if (id==60) text+="\n"+words.hypnotize(sp*spells[id].power+effect);
        else if (id==29) text+="\n"+words.fireShield(ms);
        else continue;
        if (enabled(b,SpellTrainer)) {
            auto line=lessonInfo(e,id);
            if (!line.empty()) text+="\nTraining  "+line;
        }
        if (id==15) {
            for (int mask:{1,2,4,8}) {
                int n=e.terrain&mask?3:std::min(3,h.career.skills[schoolSkill(mask)]);
                r.places[id]|=1<<n;
            }
        } else r.places[id]=1<<rank;
        label(r.text[id],text);
    }
}
