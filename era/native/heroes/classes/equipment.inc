// Thresholds are cumulative and require distinct equipped pieces.
struct StatTier { int count; int stat[4]; };
struct Collection {
    const char* name;
    std::initializer_list<int> items;
    std::initializer_list<StatTier> tiers;

    int count(const int* worn) const
    {
        int n=0;
        for (int piece:items) n+=worn[piece]>0;
        return n;
    }
    bool contains(int id) const
    {
        return std::find(items.begin(),items.end(),id)!=items.end();
    }
};

enum Set { Dark,Light,Dragon,Devil,Battle,Honor,Orbs,Fortune,Basilisk,Tomes,Traveler,
           Magus,Soldier,Pegasus,Veil,Diplomats,Eagle,Glass,Titan,Angels,Magi };

constexpr Collection sets[]={
    {"Darkness",{104,14,20,26,8,56},{{3,{0,0,3,3}},{4,{2,0,0,0}},{5,{2,2,2,2}},{6,{4,4,4,4}}}},
    {"Light",{103,13,22,25,9,98},{{3,{0,0,3,3}},{5,{2,2,2,2}},{6,{4,4,4,4}}}},
    {"Dragon",{41,42,43,44,39,40},{{3,{0,0,3,3}},{4,{4,1,1,1}},{5,{1,4,1,1}},{6,{2,2,2,2}}}},
    {"Devil",{11,17,23,29,101},{{3,{1,1,1,1}},{4,{2,2,0,0}}}},
    {"Battle",{7,16,100,28,21},{{3,{2,2,0,0}},{4,{1,1,1,1}},{5,{2,2,2,2}}}},
    {"Honor",{49,50,51,108},{}},
    {"Elemental Orbs",{79,80,81,82},{}},
    {"Fortune",{45,46,47,48},{}},
    {"Basilisk",{10,15,19,27},{{2,{0,0,0,2}},{3,{2,2,2,2}},{4,{3,3,3,3}}}},
    {"Tomes",{86,87,88,89},{{2,{0,0,3,3}},{3,{0,0,5,0}}}},
    {"Adventurer",{164,166,167},{{3,{3,3,3,3}}}},
    {"Mage",{163,168,165},{{3,{3,3,3,3}}}},
    {"Warrior",{161,162,169},{{3,{3,3,3,3}}}},
    {"Pegasus",{97,69,99},{}},
    {"Veil",{57,58,59},{}},
    {"Vestments of Authority",{66,67,68},{}},
    {"Vision of the Eagle",{63,64,65},{}},
    {"Looking Glass",{52,53},{{2,{1,1,1,1}}}},
    {"Titan",{12,18,24,30},{}},
    {"Angels",{31,32,33,34,35,36},{{6,{2,2,2,2}}}},
    {"Magi",{76,77,78},{}}
};

constexpr struct { int item, stat[4]; } personal[]={
    {58,{0,2,0,0}},{135,{3,3,2,2}},{138,{0,0,5,0}},{161,{1,1,1,1}},
    {162,{6,-3,-3,-3}},{163,{0,2,0,0}},{164,{1,0,1,0}},{165,{-1,-1,6,0}},
    {166,{1,1,1,1}},{167,{-1,-1,-1,-1}},{169,{1,1,0,0}},{170,{0,0,3,3}},
    {146,{4,0,0,0}},{147,{0,4,0,0}},{148,{4,0,0,0}},{149,{1,1,1,1}},
    {151,{0,0,3,0}},{152,{3,0,0,0}},{154,{0,3,0,0}},{155,{0,0,3,0}}
};

void artifact(const Book&,const Artifact& e,ArtifactResult& r)
{
    const int id=e.id;
    r.cost=amount(int64_t(r.cost)+1000);
    if (id==112 || id==114) r.rarity=1;
    else if (oneOf(id,{49,78,97,103,68,116,117,109,111,113,110,66,57,71,142})) r.rarity=2;
    else if (oneOf(id,{22,38,98,70,59,115,123,141,143,160})) r.rarity=3;
    else if (id==108) r.rarity=4;
    static constexpr int positions[]={4,6,4,1,3,8,2,7,5,7};
    if (id>=146 && id<=155) r.slot=positions[id-146];
    if (sets[Tomes].contains(id)) r.stowDuplicate=2;
    else if (oneOf(id,{45,46,47,48,49,50,51,63,64,65,164,165})) r.stowDuplicate=1;
}

struct Contribution {
    int stats[4]={};
    int morale=0, luck=0;
};

Contribution contribution(const int* worn)
{
    Contribution c;
    for (const auto& own:personal)
        if (worn[own.item])
            for (int i=0;i<4;++i) c.stats[i]+=worn[own.item]*own.stat[i];
    for (const auto& set:sets) {
        const int n=set.count(worn);
        for (const auto& tier:set.tiers)
            if (n>=tier.count)
                for (int i=0;i<4;++i) c.stats[i]+=tier.stat[i];
    }
    c.luck=worn[168]>0;
    c.morale=c.luck+(sets[Angels].count(worn)>=5);
    return c;
}

void equipment(const Book&,const Equipment& e,EquipmentResult& r)
{
    int worn[171]={};
    for (int i=0;i<19;++i) {
        int id=e.inventory.body[i];
        if (i!=e.slot && unsigned(id)<171) ++worn[id];
    }
    auto base=contribution(worn);
    if (e.phase==EquipmentPhaseCombat) {
        if (e.week==35) r.extraPower=std::clamp(e.nativePower+base.stats[2],0,249);
    } else if (e.phase==EquipmentPhaseRestore) {
        r.morale=base.morale;
        r.luck=base.luck;
    } else if (unsigned(e.changed.item)<171) {
        ++worn[e.changed.item];
        auto plus=contribution(worn);
        int sign=e.phase==EquipmentPhaseEquip ? 1 : -1;
        for (int i=0;i<4;++i) r.stats[i]=sign*(plus.stats[i]-base.stats[i]);
        r.morale=sign*(plus.morale-base.morale);
        r.luck=sign*(plus.luck-base.luck);
    }
}

void recipe(const Book& b,const ArtifactRecipe& e,DetailNote& r)
{
    const auto& training=b.text.advanced_classes.training;
    string text;
    auto piece=[&](int id) {
        const auto& bag=e.inventory;
        const bool worn=std::find(std::begin(bag.body),std::end(bag.body),id)!=std::end(bag.body);
        const bool packed=std::find(std::begin(bag.pack),std::end(bag.pack),id)!=std::end(bag.pack);
        const auto name=b.name(thingArtifact,id);
        text+="\n"+(worn?training.wornPiece(name):packed?training.packedPiece(name):name);
    };
    for (const auto& set:sets)
        if (set.contains(e.item)) {
            text="\n\n{"+string(set.name)+"}";
            for (int id:set.items) piece(id);
            break;
        }
    if (text.empty() && e.product>=0 && e.count) {
        if (!e.named) text="\n\n{"+b.name(thingArtifact,e.product)+"}";
        for (int i=0;i<e.count;++i) piece(e.parts[i]);
    }
    if (!text.empty()) label(r.text,text);
}

int efficiencyBonus(const Adventurer& h)
{
    int n=sets[Honor].count(h.worn);
    return n>=4?40:n==3?10:0;
}

int omen(const Adventurer& h)
{
    return std::min(3,(sets[Fortune].count(h.worn)>=3)+h.worn[47]+h.worn[14]+h.worn[63]);
}

void describe(const Book& b,const Description& e,DescriptionResult& r)
{
    const auto& training=b.text.advanced_classes.training;
    if ((e.kind==2 || e.kind==9) && unsigned(e.id)<28) {
        const auto& row=curves[e.id];
        const char* name=lessonName(b,e.id);
        if (!e.rank) {
            label(r.text,name);
            return;
        }
        string text=string("{")+rankName[e.rank]+" "+name+"}\n";
        if (warfareSkill(e.id) && b.has("warfare")) {
            for (int id:{skill::ballistics,skill::artillery,skill::firstAid})
                text+="\n"+string(curves[id].name)+" "+to_string(rankValue(id,e.rank))+"  "+curves[id].effect;
            label(r.text,text);
            return;
        }
        const int value=rankValue(e.id,e.rank);
        text+="\n"+string(row.effect);
        if (value) text+="\nRank value "+to_string(value);
        label(r.text,text);
    } else if (e.kind==7) {
        static constexpr const char* names[]={
            "Commander's Full Helmet","Precious Longsword","Commander's Round Shield","Noble Ring of Quicksand",
            "Crystal Ring of Magic","King's Necklace","Royal Armor","Glittering Surcoat of Quicksand",
            "Heavy Boots of Quicksand","Horn of Magic Energy"
        };
        if (e.id>=161 && e.id<=170) label(r.text,names[e.id-161]);
        if (e.id==142) label(r.text,"Ballista Arrow");
        if (e.id==143) label(r.text,"Summoning Scroll");
    } else if (e.kind==1) {
        string text=r.text;
        if (e.id>=161 && e.id<=170) text=b.name(thingArtifact,e.id);
        for (const auto& own:personal)
            if (own.item==e.id) {
                text+="\nAttack, Defense, Power, Knowledge";
                for (int n:own.stat) text+=" "+to_string(n);
            }
        if (e.id==49) text+="\n"+training.careerPoint();
        if (e.id==139 && enabled(b,SpellTrainer)) text+="\n"+training.spellTraining();
        for (const auto& set:sets)
            if (set.contains(e.id)) text+="\n"+training.setPiece(set.name);
        if (text.size()<640) label(r.text,text);
    } else if (e.kind==8 && e.id==4 && e.subject==21) {
        label(r.text,training.amplifier());
    }
}
