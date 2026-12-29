void specialty(const Book& b,const HeroDetail& e,DetailNote& r)
{
    const auto& training=b.text.advanced_classes.training;
    const auto& h=e.leader;
    int id=e.subject, level=h.level;
    if (e.ability==0 && unsigned(id)<28) {
        int base=rankValue(id,h.career.skills[id]);
        int gain=percent(id==12?base/2:base,level*(id==13?5:3));
        string text=string("{")+e.name+" - "+lessonName(b,id)+"}\n"+curves[id].effect;
        if (id==3) text+="\n"+training.scouting(4*level+75);
        else if (id==4) {
            auto terms=appeal(h);
            text+="\n"+training.diplomacy(num::chance{terms.probability},num::recruits{terms.extra+2});
        } else if (id==5) text+="\n"+training.recruitment(3*level);
        else if (id==8) text+="\n"+training.empower();
        else if (id==9) text+="\n"+training.luckyBlow(10+level);
        else if (id==25 || (id>=14 && id<=17))
            text+="\n"+training.regainCast(std::min(level+9,100));
        else if (gain) text+="\n"+training.specialtyBonus(gain);
        label(r.text,text);
        r.picture=20; r.item=3*id+5;
    } else if (e.ability==1 && unsigned(id)<197) {
        if (id==146) {
            label(r.text,h.hero==81?training.machineEfficiency(level+14):
                training.ballistaShots(1+std::min(5,level/20)));
            r.picture=20; r.item=65;
        } else if (!b.has("creature_specialists")) {
            auto t=specialist(level,e.tier,e.attack,e.defense);
            string text=b.name(thingUnits,id)+"\n";
            if (id==130) text+="Health +"+to_string(std::max(0,level*2-52));
            else text+="Attack +"+to_string(t.attack)+", Defense +"+to_string(t.defense)+
                ", damage +"+to_string(t.damage)+", health +"+to_string(t.health)+"%, speed +1.";
            label(r.text,text);
            r.picture=21; r.item=id;
        }
    } else if (e.ability==2) {
        label(r.text,training.production(str::hero{e.name},num::bonus{1+level/10}));
    } else if (e.ability==3 && unsigned(id)<70) {
        string text="{"+b.name(thingSpell,id)+"}";
        int gain=specialtyEffect(h,id);
        if (gain) text+="\n"+training.spellEffect(gain);
        else if (id==38 || id==39)
            text+="\n"+training.recoveredHealth(20*(level+h.primary[2]));
        else if (id==57) text+="\n"+training.criticalStrike();
        else if (oneOf(h.hero,{88,129})) text+="\n"+training.summonedHealth(22+3*level);
        else if (id==37 && h.hero==25) text+="\n"+(level>=50?training.quadrupleHealing():training.doubleHealing());
        else if (id==2 && oneOf(h.hero,{4,36,105,128})) text=training.commanderSkills(e.name);
        else if (id==13 || (id>=15 && id<=24)) {
            constexpr int steps[]={10,0,7,8,10,16,15,10,10,13,12,15};
            const int interval=steps[id-13];
            text+="\n"+training.extraCasts(num::casts{level/interval},num::levels{interval});
        } else return;
        label(r.text,text);
        r.picture=9; r.item=id;
    }
}

void details(const Book& b,const HeroSheet& e,DetailNote& r)
{
    const auto& training=b.text.advanced_classes.training;
    auto& d=e.detail;
    auto& h=d.leader;
    switch (d.topic) {
    case TopicSpecialty: specialty(b,d,r); break;
    case TopicArtifact: recipe(b,d.recipe,r); break;
    case TopicMana:
        label(r.text,training.dailyMana(str::hero{d.name},num::mana{d.amount}));
        break;
    case TopicLuck: {
        int n=h.career.skills[9]+d.amount+3*h.worn[108]+2*d.grail;
        for (int id:sets[Fortune].items) n+=e.career.equipped[id];
        auto odds=fortune(n,h.career.skills[9],h.specialty==9,h.level,sets[Fortune].count(h.worn)==4);
        r.picture=n>0?11:n?13:12;
        label(r.text,n<0?training.badLuck(num::luck{n},num::chance{odds.chance}):
            training.goodLuck(num::luck{n},num::chance{odds.chance},num::damage{odds.power}));
        break;
    }
    case TopicGathered:
        if (h.career.path==Explorer && h.career.level==5) {
            string text=b.text.advanced_classes.career.weeklyGrowth();
            for (int i=0;i<7;++i) text+="\nTier "+to_string(i+1)+"   "+to_string(d.counts[i]);
            label(r.text,text);
        }
        break;
    case TopicDiplomacy:
        if (h.career.skills[4]) {
            auto t=appeal(h);
            label(r.text,training.recruitOffer(num::chance{t.probability},num::troops{t.extra+2},
                num::cost{t.gold(100,enabled(b,ClassicDiplomacy))}));
        }
        break;
    }
}

void personSheet(const Book& b,const HeroSheet& e,HeroSheetResult& r)
{
    if (e.view==SheetCareer && e.id>=0)
        career(b,e.id,e.hero,e.level,e.limit,e.ranks,e.career,r.career);
    if (e.view==SheetOfficer) officerBook(b,e.study,r.book);
    if (e.view==SheetDetails) details(b,e,r.detail);
}

void personControl(const Book& b,const HeroCommand& e,HeroCommandResult& r)
{
    if (e.control==ControlSkill) necromancy(b,e,r);
    else if (e.control==ControlArtifact) inspect(b,e,r);
    else if (e.control==ControlOfficer) officerStudy(b,e,r);
    else if (e.control==ControlCareer && e.view==SheetCareer) {
        if (e.phase!=CommandStart && (e.phase!=CommandInput || !e.interactive || !e.amount)) return;
        r.action=CommandAdvance;
        career(b,e.hero,e.name,e.level,e.limit,e.ranks,e.career,r.career,&r,e.interactive,
               e.phase==CommandInput?e.amount:0);
    }
}

void levelUp(const Book& b,const HeroLevel& e,HeroLevelResult& r)
{
    if (!e.career) return;
    if (e.phase==HeroLevelPhasePrepare) prepareCareer(b,e,r);
    else if (e.phase==HeroLevelPhaseLessons && e.owned && !(e.setup && e.human)) {
        r.action=HeroLevelActionTrain;
        officerLesson(b,e,r.officer);
        workshopLesson(b,e,r.lesson);
    } else if (e.phase==HeroLevelPhaseLearned && e.started) r.action=HeroLevelActionReview;
}

void introduction(const Book& b,const Greeting& e,GreetingResult& r)
{
    if (!e.shown[0]) label(r.text[0],b.text.advanced_classes.career.introduction());
    if (!e.shown[1]) label(r.text[1],b.text.advanced_classes.training.introduction());
}

void shortcuts(const Book& b,const ScreenCommand& e,ScreenCommandResult& r)
{
    if (!e.down) return;
    const bool right=e.device==InputRight;
    if (e.screen==0 && right) {
        if (e.role==TargetKingdom) {
            static constexpr const char* goods[]={"Wood","Mercury","Ore","Sulfur","Crystal","Gems","Gold"};
            string text=b.text.advanced_classes.career.resourceChanges();
            for (int i=0;i<7;++i) text+="\n"+string(goods[i])+"  "+to_string(e.stockChanges[i]);
            r.action=RequestNotice; r.popup=1;
            label(r.notice,text);
        } else if (e.role==TargetEndTurn && unsigned(e.magicWeek)<std::size(weeks)) {
            const auto& week=weeks[e.magicWeek];
            r.action=RequestNotice; r.allowNative=1;
            r.picture=week.icon; r.item=week.item;
            label(r.notice,week.text);
        }
        return;
    }
    if (e.hero<0) return;
    const bool modified=e.shift || e.ctrl || e.alt;
    int choice=-1;
    if (e.screen==3 && e.role==TargetMana) choice=6;
    if (e.screen==2) {
        if (e.device==InputKeyboard) {
            if (e.key==PressW) choice=0;
            if (e.key==PressA) choice=1;
            if (e.key==PressE) choice=8;
            if (e.key==PressR && enabled(b,SpellTrainer)) choice=3;
        } else if (e.role==TargetSpellbook && right && enabled(b,SpellTrainer)) choice=3;
        else if (e.role==TargetPortrait) choice=right?1:modified?-1:0;
        else if ((e.role==TargetName || e.role==TargetClassLabel) && right) choice=4;
        else if (e.role==TargetLuck) choice=5;
        else if (e.role==TargetExperienceIcon && right) choice=8;
        else if (e.role==TargetSpecialty) choice=7;
        else if (e.role==TargetBackpackArrow && right) choice=9;
        else if (e.role==TargetMana) {
            if (!right && modified) r.action=RequestConsume;
            else choice=6;
        }
    }
    if (choice>=0) {r.action=RequestCareer; r.selection=choice;}
}
