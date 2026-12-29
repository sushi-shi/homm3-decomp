void options(const Window& e,WindowResult& r)
{
    static constexpr int bits[]={SpellTrainer,0,EasierClasses,ClassicIcons,UndeadChoices,ShortSpells,ChooseCareer,
                                OpenMastery,OpenMastery,Deployment,WeakOfficers,ClassicDiplomacy};
    static constexpr const char* names[]={
        "Spell trainer","Ten skills","Easier classes","Classic icons","Choose undead","Shorter spells",
        "Choose a career","Open mastery","Class mastery","Tactics","Weaker commanders","Classic diplomacy"
    };
    static constexpr const char* hints[]={
        "Spells improve with practice. Starting Magic Strength is reduced.",
        "The maximum is set by the selected skill limit.",
        "Earn up to five extra class points from levels 20 through 30.",
        "Use the classic class pictures.",
        "Choose the creature raised by Necromancy.",
        "Scale spell duration with power, artifacts and mastery.",
        "Choose a career or postpone the decision when eligible.",
        "Master and Grandmaster lessons have no class requirement.",
        "Advanced lessons require a matching career and standing.",
        "Use Tactics deployment at the start of battle.",
        "Reduce commander damage, health and spell and passive abilities.",
        "Diplomacy recruits cost 250% of their usual gold price before discounts."
    };
    if (e.action==WindowActionOpen) {
        for (int i=0;i<12;++i) {
            change(r,i+1,WindowChangePicture,0,"Opt_"+to_string(i+1)+".pcx");
            writeText(r,20+i,names[i]);
            change(r,i+1,WindowChangeHint,0,hints[i]);
        }
        writeText(r,60,"Advanced Classes");
        change(r,30722,WindowChangeHint,0,"Begin the adventure");
    } else if (e.action==WindowActionRight && e.item>=1 && e.item<=12) {
        box(r,hints[e.item-1]);
        return;
    } else if (e.action==WindowActionRelease && e.item>=40 && e.item<=51) {
        r.values[0]=e.values[0]^bits[e.item-40];
    } else return;
    for (int i=0;i<12;++i)
        frame(r,40+i,i==1?e.values[1]:((r.values[0]&bits[i])!=0)^(i==8));
}

void pointsTable(const Book& b,const Window& e,WindowResult& r)
{
    static constexpr int tracks[]={Warrior,Mage,Explorer,Hunter,Druid,Battlemage};
    static constexpr int start[]={41,71,91};
    static constexpr int skills[][10]={{22,23,1,19,6,9,20,10,26,12},{25,24,7,8,18,14,15,16,17,12},{27,0,3,2,4,11,21,13,5,12}};
    if (e.action==WindowActionOpen) {
        writeText(r,20,"{"+string(e.name)+"}     Master "+to_string(e.values[6])+"     Grandmaster "+to_string(e.values[7]));
        for (int i=0;i<6;++i) writeText(r,11+i,pathName[tracks[i]]);
        string notes="Career bonuses";
        for (int i=0;i<3;++i) {
            writeText(r,22+i,string(pathName[1<<i])+" "+to_string(e.values[i]));
            notes+="\n"+string(pathName[1<<i])+" "+to_string(e.values[44+i])+
                "   Mastery +"+to_string(e.values[47+i]);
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
        notes+="\nLevels +"+to_string(e.values[50])+"   Badge +"+to_string(e.values[52]);
        writeText(r,21,notes);
    } else if (e.action==WindowActionRight) {
        int i=e.item>=26?e.item-26:e.item-11;
        if (unsigned(i)<std::size(tracks)) box(r,careerBenefits[tracks[i]]);
    }
}

struct RankPicture {
    const char* portrait;
    int icons[4];
    const char* lessons[4];
};

void careerPage(const Window& e,WindowResult& r)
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
            writeText(r,1,string(e.name)+" has been promoted!");
            writeText(r,2,"Class abilities");
            writeText(r,3,careerBenefits[now.path]);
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
        else if (e.item==19 || (e.item>=50 && e.item<=53)) box(r,careerBenefits[now.path]);
    }
}

void collections(const Book& b,const Window& e,WindowResult& r)
{
    static constexpr int order[]={Fortune,Veil,Dragon,Orbs,Eagle,Angels,Honor,Diplomats,Light,
                                  Tomes,Pegasus,Dark,Basilisk,Magus,Traveler,Soldier,Battle,Devil,Glass,Titan,Magi};
    if (e.action==WindowActionOpen) {
        writeText(r,500,"Artifact sets");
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
    case WindowKindClassOptions: options(e,r); break;
    case WindowKindPromotion: case WindowKindHeroClass: case WindowKindHeroClassTen: careerPage(e,r); break;
    case WindowKindClassTable: pointsTable(b,e,r); break;
    case WindowKindArtifactSets: collections(b,e,r); break;
    case WindowKindBonusPage: bonusPage(e,r); break;
    default: return;
    }
    if (e.action==WindowActionRelease && e.item==30722) r.close=WindowCloseAccept;
}
