std::array<string,13> bonusSubjects(const Book& b)
{
    const auto& text=b.text.advanced_classes.bonuses;
    const string commander=text.commander();
    return {"Exit",text.magic(),text.battleRecord(),text.skills(),commander,text.overview(),text.equipment(),
            text.career(),commander,commander,text.commanderSpell(),text.goldEarned(),commander};
}

void bonusTableText(const Book& b,const BonusTable& e,BonusTableResult& r)
{
    const auto& s=e.side;
    const auto& h=s.leader;
    const auto& o=s.officer;
    const auto& text=b.text.advanced_classes.bonuses;
    int path=unsigned(o.path)<std::size(officerNames)?o.path:0;
    string ability=abilities[path];
    if (o.inherited>0 && o.inherited<29) ability+="\n"+string(abilities[o.inherited]);
    if (e.spell[0]) ability+="\n"+string(e.spell);
    auto& t=r.text;
    if (e.part==3) {
        label(t[10],ability);
        return;
    }
    if (e.part==2) {
        if (unsigned(o.faction)<9) label(t[1],passives[o.faction]);
        for (int i=0;i<9;++i) if (o.second&(1<<i)) label(t[2],passives[i]);
        label(t[3],e.spell);
        return;
    }
    if (e.part==1) {
        if (!path) {
            r.plain=1;
            label(r.more,text.earnClass());
            return;
        }
        label(t[1],ability);
        label(t[2],officerNumbers(o.traits,0));
        label(t[3],officerNumbers(o.traits,4));
        label(t[4],officerNames[path]);
        label(t[5],text.credits(num::credits{o.kills},num::maximum{o.maximum}));
        if (path==17) {
            string goods;
            for (int i:e.goods) {
                if (!goods.empty()) goods+=" ";
                goods+=to_string(i);
            }
            label(r.more,text.collected(goods));
        }
        return;
    }
    const auto subjects=bonusSubjects(b);
    for (size_t i=0;i<subjects.size();++i) label(r.hint[i],subjects[i]);
    auto learn=potential(b,h);
    auto crit=critical(h,nullptr,o,e.week,false);
    int ms=strength(b,h,o,s.mana,s.maximum,e.week,e.area,e.boosted);
    string magic=text.magicReport(num::strength{ms},num::damage{share(h,0,e.power,0)+rankValue(25,h.career.skills[25])},
        num::criticalChance{crit.chance},num::criticalDamage{crit.power},num::piercing{piercing(h)});
    if (enabled(b,SpellTrainer))
        magic+="\n"+text.training(num::quota{learn.quota},num::chance{learn.probability});
    label(t[1],magic);
    label(t[2],text.battleReport(num::victories{e.battles},num::heroes{e.heroes},num::chambers{e.chambers},
        num::weaponDamage{e.weapons},num::spellDamage{e.spells},num::minutes{e.minutes}));
    auto machine=output(h,e.plan);
    auto shot=volley(h,machine.efficiency,e.specialtyKind,e.specialtySubject);
    auto magicShot=ray(h);
    label(t[3],text.skillReport(num::necromancy{e.necromancy},num::scouting{e.limit},
        num::efficiency{machine.efficiency},num::shots{machine.shots}));
    label(t[5],text.title(s.name));
    int heal=healing(h,e.plan,e.commanded?&o:nullptr);
    string gear=text.healing(num::low{heal/2},num::high{heal},num::remaining{e.capacity});
    if (h.worn[4] && h.career.skills[20])
        gear+="\n"+text.ballista(num::low{shot.low},num::high{shot.high});
    if (h.career.skills[11])
        gear+="\n"+text.artillery(num::base{magicShot.base},num::multiplier{magicShot.multiplier});
    for (auto& set:sets) {
        int count=set.count(h.worn);
        if (count>=2) gear+="\n"+string(set.name)+" "+to_string(count)+"/"+to_string(set.items.size());
    }
    label(t[6],gear);
    auto physical=physicalCritical(h);
    string active=text.careerReport(str::career{title(h.career.path,h.career.level)},
        num::criticalChance{physical.chance},num::criticalDamage{physical.power});
    if (h.career.path==Explorer && h.career.level==5)
        active+="\n"+text.weeklyGrowth(b.measure("advanced_classes",Metric::Growth,100,
            sets[Traveler].count(h.worn)==3?std::min(5,h.victories[2]/20):0));
    label(t[7],active);
    label(t[11],text.incomeReport(num::scouting{e.found[0]},num::estates{e.found[1]},num::brute{e.found[2]},
        num::treatment{e.found[3]},num::goblin{e.found[4]}));
    if (!e.commanded) {
        label(t[4],text.noCommander());
        return;
    }
    string officer=text.commanderReport(num::level{o.level},num::credits{o.kills},num::maximum{o.maximum});
    for (int i=0;i<9;++i) if (passive(o,i)) officer+="\n"+string(passives[i]);
    if (o.spell>=15 && o.spell<=26) {
        int multiplier=share(h,o.spell,e.power,enabled(b,SpellTrainer)?e.upgrade[o.spell]:0);
        auto attack=commanderDamage(b,h,o,s.mana,multiplier,o.spell,-1,nullptr,false);
        officer+="\n"+text.spellCost(num::damage{attack.damage},num::mana{attack.cost});
    }
    label(t[4],officer);
    label(t[8],officerNumbers(o.traits,0));
    label(t[9],officerNumbers(o.traits,4));
    label(t[10],ability);
    label(t[12],officerNames[path]);
}

void bonusPage(const Book& b,const Window& e,WindowResult& r)
{
    if (e.action!=WindowActionOpen) return;
    const auto subjects=bonusSubjects(b);
    if (unsigned(e.subject)>=subjects.size()) return;
    const auto& text=b.text.advanced_classes.bonuses;
    writeText(r,10,subjects[e.subject]);
    switch (e.subject) {
    case 1:
        writeText(r,11,text.strengthHelp());
        writeText(r,12,text.damageHelp());
        writeText(r,13,text.piercingHelp());
        writeText(r,14,text.trainingHelp());
        break;
    case 2:
        writeText(r,11,text.recordHelp());
        writeText(r,12,text.timeHelp());
        break;
    case 3:
        writeText(r,11,text.efficiencyHelp());
        writeText(r,12,text.machinesHelp());
        break;
    case 6:
        writeText(r,11,text.artilleryHelp());
        writeText(r,12,text.setsHelp());
        break;
    case 7:
        writeText(r,11,text.criticalHelp());
        writeText(r,12,text.growthHelp());
        break;
    case 11:
        writeText(r,11,text.incomeHelp());
        break;
    }
}
