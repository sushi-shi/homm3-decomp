void options(const Book& b,const Window& e,WindowResult& r)
{
    const auto& text=b.text.advanced_classes.guide;
    struct Option { int bit; const Message<>& name; const Message<>& hint; };
    const Option choices[]={
        {SpellTrainer,text.spellTrainer,text.spellTrainerHint},
        {0,text.tenSkills,text.tenSkillsHint},
        {EasierClasses,text.easierClasses,text.easierClassesHint},
        {ClassicIcons,text.classicIcons,text.classicIconsHint},
        {UndeadChoices,text.chooseUndead,text.chooseUndeadHint},
        {ShortSpells,text.shorterSpells,text.shorterSpellsHint},
        {ChooseCareer,text.chooseCareer,text.chooseCareerHint},
        {OpenMastery,text.openMastery,text.openMasteryHint},
        {OpenMastery,text.classMastery,text.classMasteryHint},
        {Deployment,text.tactics,text.tacticsHint},
        {WeakOfficers,text.weakerCommanders,text.weakerCommandersHint},
        {ClassicDiplomacy,text.classicDiplomacy,text.classicDiplomacyHint}
    };
    if (e.action==WindowActionOpen) {
        for (int i=0;i<int(std::size(choices));++i) {
            change(r,i+1,WindowChangePicture,0,"Opt_"+to_string(i+1)+".pcx");
            writeText(r,20+i,choices[i].name());
            change(r,i+1,WindowChangeHint,0,choices[i].hint());
        }
        writeText(r,60,text.title());
        change(r,30722,WindowChangeHint,0,text.beginHint());
    } else if (e.action==WindowActionRight && e.item>=1 && e.item<=int(std::size(choices))) {
        box(r,choices[e.item-1].hint());
        return;
    } else if (e.action==WindowActionRelease && e.item>=40 && e.item<40+int(std::size(choices))) {
        r.values[0]=e.values[0]^choices[e.item-40].bit;
    } else return;
    for (int i=0;i<int(std::size(choices));++i)
        frame(r,40+i,i==1?e.values[1]:((r.values[0]&choices[i].bit)!=0)^(i==8));
}

void pointsTable(const Book& b,const Window& e,WindowResult& r)
{
    static constexpr int tracks[]={Warrior,Mage,Explorer,Hunter,Druid,Battlemage};
    static constexpr int start[]={41,71,91};
    static constexpr int skills[][10]={{22,23,1,19,6,9,20,10,26,12},{25,24,7,8,18,14,15,16,17,12},{27,0,3,2,4,11,21,13,5,12}};
    if (e.action==WindowActionOpen) {
        const auto& text=b.text.advanced_classes.guide;
        writeText(r,20,text.standing(str::hero{e.name},num::master{e.values[6]},num::grandmaster{e.values[7]}));
        for (int i=0;i<6;++i) writeText(r,11+i,pathName[tracks[i]]);
        for (int i=0;i<3;++i) {
            writeText(r,22+i,string(pathName[1<<i])+" "+to_string(e.values[i]));
            for (int j=0;j<10;++j) {
                int id=skills[i][j];
                int item=j==9 && i?59+2*i:start[i]+j;
                if (careerSkill(id,b.has("warfare"))!=id) continue;
                string name=lessonName(b,id);
                if (e.values[16+id]) name="{"+name+"}";
                writeText(r,item,name);
                string values;
                for (int k:careers[id].points) values+=to_string(k)+" ";
                writeText(r,item+(j==9 && i?1:10),values);
            }
        }
        writeText(r,21,text.careerBonuses(
            str::warrior{pathName[Warrior]},num::warriorPoints{e.values[44]},num::warriorMastery{e.values[47]},
            str::mage{pathName[Mage]},num::magePoints{e.values[45]},num::mageMastery{e.values[48]},
            str::adventurer{pathName[Explorer]},num::adventurerPoints{e.values[46]},num::adventurerMastery{e.values[49]},
            num::levels{e.values[50]},num::badge{e.values[52]}));
    } else if (e.action==WindowActionRight) {
        int i=e.item>=26?e.item-26:e.item-11;
        if (unsigned(i)<std::size(tracks)) box(r,careerBenefits(b,tracks[i]));
    }
}

struct RankPicture {
    const char* portrait;
    int icons[4];
    const char* lessons[4];
};

void careerPage(const Book& b,const Window& e,WindowResult& r)
{
    const bool promotion=e.window==WindowKindPromotion;
    auto now=standing(e.values[3],e.values,e.values[6],e.values[7]);
    static constexpr RankPicture portraits[]={
        {"",{},{}},
        {"MWar",{1,36},{"Training","Critical hits"}},
        {"MMage",{53,70},{"Extra cast","Resistance"}},
        {"BM",{53,1,75,37},{"Extra cast","Training","Precast","Intimidation"}},
        {"MAdv",{50,58},{"Plunder","Horsemaster"}},
        {"Hunter",{1,50,10,21},{"Training","Plunder","First shot","Magic block"}},
        {"Druid",{53,63,68,61},{"Extra cast","Healing","Resistance","Concentration"}},
        {"GMWar",{5,80,44,52},{"Elite troops","Critical hits","Retaliation","Commander"}},
        {"GMMage",{56,70,47,55},{"Extra cast","Resistance","Foresight","Channeling"}},
        {"GMAdv",{81,11,49,43},{"Plunder","Landlord","Growth","Coordinated attack"}}
    };
    if (e.action==WindowActionOpen) {
        string heading=title(now.path,now.level);
        if (promotion) {
            const auto& text=b.text.advanced_classes.guide;
            writeText(r,1,text.promoted(e.name));
            writeText(r,2,text.classAbilities());
            writeText(r,3,careerBenefits(b,now.path));
            writeText(r,4,heading);
        } else {
            string points;
            for (int i=0;i<3;++i) points+=string(pathName[1<<i])+" "+to_string(e.values[i])+"\n";
            writeText(r,20,heading);
            writeText(r,33,points);
            change(r,45,WindowChangeX,19); change(r,45,WindowChangeY,19);
            change(r,45,WindowChangeWidth,58); change(r,45,WindowChangeHeight,64);
        }
        if (!now.path) return;
        int picture=now.level==5?(now.path==Warrior?7:now.path==Mage?8:9):now.path;
        const auto& row=portraits[picture];
        int variant=e.values[(now.level==5 || row.icons[2])?10:9];
        string file=row.portrait+to_string(variant)+(e.values[8]?"w.pcx":"m.pcx");
        if (e.subject==152) file="Roland.pcx";
        if (e.subject==146) file="Catherin.pcx";
        if (e.subject==74) file="Sandro.pcx";
        change(r,19,WindowChangePicture,0,file);
        for (int i=0;i<4 && row.icons[i];++i) {
            change(r,50+i,WindowChangePicture,0,"skill"+to_string(row.icons[i])+(e.values[11]?"C.pcx":".pcx"));
            writeText(r,60+i,row.lessons[i]);
        }
    } else if (!promotion && e.item==45 && e.action==WindowActionPress && !(e.shift || e.ctrl || e.alt)) {
        r.box.kind=BoxWindow; r.next=WindowKindClassTable; r.subject=e.subject;
    } else if (e.action==WindowActionRight) {
        if (e.item==45) r.close=WindowCloseAccept;
        else if (e.item==19 || (e.item>=50 && e.item<=53)) box(r,careerBenefits(b,now.path));
    }
}

void collections(const Book& b,const Window& e,WindowResult& r)
{
    static constexpr int order[]={Fortune,Veil,Dragon,Orbs,Eagle,Angels,Honor,Diplomats,Light,
                                  Tomes,Pegasus,Dark,Basilisk,Magus,Traveler,Soldier,Battle,Devil,Glass,Titan,Magi};
    if (e.action==WindowActionOpen) {
        writeText(r,500,b.text.advanced_classes.guide.artifactSets());
        int count=e.subject==1?int(std::size(order)):19;
        for (int i=0;i<count;++i) writeText(r,400+i,sets[order[i]].name);
    } else if (e.action==WindowActionRight && unsigned(e.item-400)<std::size(order)) {
        const auto& set=sets[order[e.item-400]];
        string text=string("{")+set.name+"}";
        for (int id:set.items) text+="\n"+b.name(thingArtifact,id);
        box(r,text);
    }
}

void classWindow(const Book& b,const Window& e,WindowResult& r)
{
    switch (e.window) {
    case WindowKindClassOptions: options(b,e,r); break;
    case WindowKindPromotion: case WindowKindHeroClass: case WindowKindHeroClassTen: careerPage(b,e,r); break;
    case WindowKindClassTable: pointsTable(b,e,r); break;
    case WindowKindArtifactSets: collections(b,e,r); break;
    case WindowKindBonusPage: bonusPage(b,e,r); break;
    default: return;
    }
    if (e.action==WindowActionRelease && e.item==30722) r.close=WindowCloseAccept;
}
