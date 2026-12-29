constexpr const char* subjects[]={
    "Exit", "Magic", "Battle record", "Skills", "Commander", "Bonuses", "Equipment",
    "Career", "Commander", "Commander", "Commander spell", "Gold earned", "Commander"
};

void bonusTableText(const Book& b,const BonusTable& e,BonusTableResult& r)
{
    const auto& s=e.side;
    const auto& h=s.leader;
    const auto& o=s.officer;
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
            label(r.more,"Defeat a stack to earn a class. A further promotion becomes available after 30 credits.");
            return;
        }
        label(t[1],ability);
        label(t[2],officerNumbers(o.traits,0));
        label(t[3],officerNumbers(o.traits,4));
        label(t[4],officerNames[path]);
        label(t[5],"Credits "+to_string(o.kills)+"/"+to_string(o.maximum));
        if (path==17) {
            string goods="Collected";
            for (int i:e.goods) goods+=" "+to_string(i);
            label(r.more,goods);
        }
        return;
    }
    for (int i=0;i<13;++i) label(r.hint[i],subjects[i]);
    auto learn=potential(b,h);
    auto crit=critical(h,nullptr,o,e.week,false);
    int ms=strength(b,h,o,s.mana,s.maximum,e.week,e.area,e.boosted);
    string magic="Magic Strength "+to_string(ms)+"\nDamage "+to_string(share(h,0,e.power,0)+rankValue(25,h.career.skills[25]))+
        "%\nCritical chance "+to_string(crit.chance)+"%\nCritical damage "+to_string(crit.power)+
        "%\nPiercing "+to_string(piercing(h))+"%";
    if (enabled(b,SpellTrainer)) magic+="\nTraining "+to_string(learn.quota)+" at "+to_string(learn.probability)+"%";
    label(t[1],magic);
    label(t[2],"Victories "+to_string(e.battles)+"\nHeroes defeated "+to_string(e.heroes)+
        "\nChambers taken "+to_string(e.chambers)+"\nWeapon damage "+to_string(e.weapons)+
        "\nSpell damage "+to_string(e.spells)+"\nMinutes played "+to_string(e.minutes));
    auto machine=output(h,e.plan);
    auto shot=volley(h,machine.efficiency,e.specialtyKind,e.specialtySubject);
    auto magicShot=ray(h);
    label(t[3],"Necromancy "+to_string(e.necromancy)+"%\nScouting "+to_string(e.limit)+
        "\nWar machine efficiency "+to_string(machine.efficiency)+"%\nBallista shots "+to_string(machine.shots));
    label(t[5],string(s.name)+" - Bonuses");
    int heal=healing(h,e.plan,e.commanded?&o:nullptr);
    string gear="Health restored "+to_string(heal/2)+"-"+to_string(heal)+"\nRemaining "+to_string(e.capacity);
    if (h.worn[4] && h.career.skills[20]) gear+="\nBallista "+to_string(shot.low)+"-"+to_string(shot.high);
    if (h.career.skills[11]) gear+="\nMagic artillery "+to_string(magicShot.base)+" x"+to_string(magicShot.multiplier);
    for (auto& set:sets) {
        int count=set.count(h.worn);
        if (count>=2) gear+="\n"+string(set.name)+" "+to_string(count)+"/"+to_string(set.items.size());
    }
    label(t[6],gear);
    auto physical=physicalCritical(h);
    string active=title(h.career.path,h.career.level);
    active+="\nCritical chance "+to_string(physical.chance)+"%\nCritical damage "+to_string(physical.power)+"%";
    if (h.career.path==Explorer && h.career.level==5)
        active+="\nWeekly growth "+to_string(b.measure("advanced_classes",Metric::Growth,100,
            sets[Traveler].count(h.worn)==3?std::min(5,h.victories[2]/20):0))+"%";
    label(t[7],active);
    string income;
    static constexpr const char* source[]={"Scouting","Estates","Brute","Treatment","Goblin"};
    for (int i=0;i<5;++i) income+=string(source[i])+" "+to_string(e.found[i])+"\n";
    label(t[11],income);
    if (!e.commanded) {
        label(t[4],"No active commander");
        return;
    }
    string officer="Level "+to_string(o.level)+"\nCredits "+to_string(o.kills)+"/"+to_string(o.maximum);
    for (int i=0;i<9;++i) if (passive(o,i)) officer+="\n"+string(passives[i]);
    if (o.spell>=15 && o.spell<=26) {
        int multiplier=share(h,o.spell,e.power,enabled(b,SpellTrainer)?e.upgrade[o.spell]:0);
        auto attack=commanderDamage(b,h,o,s.mana,multiplier,o.spell,-1,nullptr,false);
        officer+="\nSpell damage "+to_string(attack.damage)+" at "+to_string(attack.cost)+" mana.";
    }
    label(t[4],officer);
    label(t[8],officerNumbers(o.traits,0));
    label(t[9],officerNumbers(o.traits,4));
    label(t[10],ability);
    label(t[12],officerNames[path]);
}

void bonusPage(const Window& e,WindowResult& r)
{
    if (e.action!=WindowActionOpen || unsigned(e.subject)>=std::size(subjects)) return;
    writeText(r,10,subjects[e.subject]);
    switch (e.subject) {
    case 1:
        writeText(r,11,"Magic Strength controls buffs, debuffs and summons and scales with map size.");
        writeText(r,12,"Damage includes Sorcery and bonuses shared across schools.");
        writeText(r,13,"Piercing reduces the resistance of enemy units.");
        writeText(r,14,"Training shows the limit per battle and the chance to advance.");
        break;
    case 2:
        writeText(r,11,"The record includes victories, captured chambers and total damage.");
        writeText(r,12,"Time counts completed turns shorter than one hour.");
        break;
    case 3:
        writeText(r,11,"Efficiency raises machine health, healing, artillery and mana recovery.");
        writeText(r,12,"Machines improve through skills, artifacts and visits to town workshops.");
        break;
    case 6:
        writeText(r,11,"The opening volley uses Ballista damage and Magic Artillery uses Eagle Eye.");
        writeText(r,12,"Equipped pieces of the same set can grant cumulative bonuses.");
        break;
    case 7:
        writeText(r,11,"Physical critical hits affect melee and ranged attacks.");
        writeText(r,12,"A Grandmaster Adventurer attracts troops every week.");
        break;
    case 11:
        writeText(r,11,"Gold earned by this hero from scouting, Estates, the Brute, treatment and Goblin support.");
        break;
    }
}
