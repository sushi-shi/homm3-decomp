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
    label(r.pages[4],"Spell training - up to "+to_string(lessons.quota)+" improvements per battle, "+
        to_string(lessons.probability)+"% chance");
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
    label(r.pages[5],"Elemental protection and summoning each share one rank across all schools.");
}

string castHelp(const SpellBook& e)
{
    auto& h=e.leader;
    auto& f=e.force;
    auto& p=e.power;
    auto odds=critical(h,nullptr,e.officer,e.week,false);
    string text=e.view==5 ? string(e.hint) : string(e.name);
    if (e.view==4) {
        int n=f.master+f.grand+f.tomes+f.week+f.expert+f.special;
        text+=e.spent?"\nCast spent":"\nCast available";
        text+=". Extra casts left "+to_string(n)+".";
        if (grandmage(h) && p.mana>=percent(p.maximum,95)) text+="\nChanneling active.";
        if (p.foresight.spell>0) text+="\nForesight grants "+string(e.prophecy)+" +"+to_string(p.foresight.power)+"%.";
    }
    text+="\nCritical chance "+to_string(odds.chance)+"%, damage "+to_string(odds.power)+"%.";
    text+="\nPiercing "+to_string(piercing(h))+"%. ";
    return text+(e.ward<0?"No hostile cast yet.":"Resistance "+to_string(e.ward)+"%.");
}

// Spell ranks index the four entries in the engine's table. The hero's
// actual school rank still controls Master and Grandmaster abilities.
void spellBook(const Book& b,const SpellBook& e,SpellBookResult& r)
{
    if (e.view==6) {studyPages(b,e,r); return;}
    if (e.view==4 || e.view==5) {label(r.pages[0],castHelp(e)); return;}
    if (e.view==1 || e.view==2) return;
    const auto& h=e.leader;
    static constexpr int surcharge[]={0,5,15,30,50,70,90,110,130,150,170};
    r.cost=h.career.skills[25]+surcharge[std::clamp(e.casts,0,10)];
    if (e.view==3 || b.has("remagic")) return;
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
            text+="\nBase damage "+to_string(plain+r.effect[id])+".";
            if (grade>=4) {
                if (id==15) text+=" Successful arrows can increase future damage.";
                else if (oneOf(id,{16,20})) text+=" Reduces speed by "+to_string(grade-3)+".";
                else if (oneOf(id,{18,23})) text+=" Reduces Defense by "+to_string(2*(grade-3))+".";
                else if (oneOf(id,{21,22})) text+=" Sets the target on fire.";
                else if (oneOf(id,{17,19,57})) text+=" Shock increases critical spell damage and chance.";
            }
        } else if (id>=66) {
            int total=spiritHealth(b,h,id,ms,upgrade);
            text+="\nSummon "+to_string(total)+" HP of "+(grade==5?"upgraded ":"")+"elementals.";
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
            text+="\nRestore "+to_string(life+lessonEffect(id)*upgrade)+" HP.";
        } else if (reduction(id) || id==36 || (id>=41 && id<=56) || id==58) {
            int value=effect+statBonus(h,id,ms)+specialtyEffect(h,id)+lessonEffect(id)*upgrade;
            text+="\nMagic Strength "+to_string(ms)+". ";
            if (reduction(id)) text+="Reduction "+to_string(100-value)+"%.";
            else text+="Effect "+to_string(value)+".";
        } else if (id==60) text+="\nControl up to "+to_string(sp*spells[id].power+effect)+" HP.";
        else if (id==29) text+="\nReturn fire damage on melee attacks. Magic Strength "+to_string(ms)+".";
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
