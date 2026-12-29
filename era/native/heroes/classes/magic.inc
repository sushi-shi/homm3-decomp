// Advanced Classes 1.11 spell characteristics. The four values in
// each block are the untrained, Basic, Advanced and Expert values.
struct SpellRow {
    int level,schools,costs[4],power,effect[4],probability[9],value[4];
};
constexpr SpellRow spells[70]={
    {1,4,{8,7,6,5},0,{40,60,80,100},{3,5,5,5,3,5,5,3,3},{10,10,20,20}}, // Summon Boat
    {1,4,{8,7,6,5},0,{40,60,80,100},{6,4,4,4,4,4,4,4,4},{1,1,1,1}}, // Scuttle Boat
    {2,1,{16,14,12,10},0,{1,2,3,4},{2,2,2,4,2,2,2,2,2},{1,1,1,1}}, // Visions
    {1,8,{8,7,6,5},0,{0,0,0,0},{3,3,3,3,3,3,3,3,3},{1,1,1,1}}, // View Earth
    {2,4,{16,14,12,10},0,{0,0,0,0},{2,2,2,4,2,2,2,0,2},{1,1,1,1}}, // Disguise
    {1,1,{8,7,6,5},0,{0,0,0,0},{3,3,3,3,3,3,3,3,3},{1,1,1,1}}, // View Air
    {5,1,{32,28,24,20},0,{20,40,60,80},{0,16,16,16,16,12,0,0,13},{30,30,40,50}}, // Fly
    {4,4,{32,28,24,20},0,{40,60,80,100},{10,10,10,10,10,10,0,0,10},{15,15,20,25}}, // Water Walk
    {5,4,{40,35,30,30},0,{1,1,1,2},{0,20,14,16,16,16,0,0,13},{30,30,40,50}}, // Dimension Door
    {5,8,{35,30,30,25},0,{0,0,0,0},{0,10,10,10,10,10,0,0,10},{5,5,70,70}}, // Town Portal
    {1,8,{8,6,6,6},0,{0,0,0,0},{4,4,6,4,4,4,6,6,4},{1,1,1,1}}, // Quicksand
    {1,2,{12,10,10,8},20,{25,25,50,100},{8,8,8,6,8,12,8,2,4},{1,1,1,1}}, // Land Mine
    {2,8,{10,10,10,12},0,{0,0,0,0},{4,4,8,2,8,8,4,4,8},{1,1,1,1}}, // Force Field
    {2,2,{8,6,6,8},20,{10,10,20,50},{4,4,4,12,4,4,4,4,8},{1,1,1,1}}, // Fire Wall
    {2,8,{12,10,8,8},1,{2,2,3,4},{4,8,4,6,4,4,4,50,4},{1,1,1,1}}, // Earthquake
    {1,15,{6,6,6,6},10,{10,20,30,40},{30,30,30,30,30,30,30,30,30},{10,10,10,10}}, // Magic Arrow
    {2,4,{10,8,8,8},20,{0,40,60,80},{50,50,6,0,6,6,4,50,25},{20,20,20,20}}, // Ice Bolt
    {3,1,{13,10,10,10},30,{0,15,30,60},{4,4,50,20,6,50,50,4,25},{25,25,25,25}}, // Lightning Bolt
    {5,8,{30,30,30,30},65,{30,30,60,120},{0,16,14,16,20,12,0,0,13},{75,75,75,75}}, // Implosion
    {4,1,{25,20,20,25},35,{0,20,30,50},{10,10,10,10,10,10,0,0,10},{75,75,75,75}}, // Chain Lightning
    {3,4,{12,9,9,9},20,{0,25,50,100},{16,16,16,0,12,12,12,4,12},{12,12,12,12}}, // Frost Ring
    {3,2,{13,10,10,11},20,{0,30,50,80},{8,8,8,50,12,16,12,2,12},{15,15,15,15}}, // Fireball
    {4,2,{20,18,18,20},30,{0,20,40,80},{5,5,5,10,5,5,0,0,10},{20,20,20,20}}, // Inferno
    {4,8,{18,14,14,14},30,{0,25,50,100},{10,10,10,10,10,10,0,0,10},{37,37,37,37}}, // Meteor Shower
    {3,8,{20,18,18,20},15,{0,10,20,40},{0,0,0,0,50,0,0,0,0},{20,20,20,20}}, // Death Ripple
    {3,1,{20,18,18,18},15,{0,10,20,40},{12,8,8,2,0,4,4,2,4},{40,40,40,40}}, // Destroy Undead
    {5,2,{40,35,35,35},30,{30,30,60,120},{0,0,0,5,5,10,0,0,0},{100,100,100,100}}, // Armageddon
    {2,8,{9,7,7,12},0,{85,80,70,85},{10,3,5,3,10,5,5,5,5},{10,10,20,20}}, // Shield
    {2,1,{9,7,7,12},0,{85,80,70,85},{4,8,8,2,4,4,8,4,4},{20,20,50,50}}, // Air Shield
    {4,2,{14,12,12,10},0,{15,15,20,20},{5,5,5,5,5,5,0,0,5},{10,10,12,15}}, // Fire Shield
    {1,1,{8,6,6,10},0,{75,70,65,70},{2,2,2,4,2,2,2,2,2},{2,2,4,4}}, // Protection from Air
    {1,2,{8,6,6,10},0,{75,70,65,70},{3,3,3,3,3,3,3,3,3},{2,2,4,4}}, // Protection from Fire
    {1,4,{8,6,6,10},0,{75,70,65,70},{3,3,3,3,3,3,3,3,3},{2,2,4,4}}, // Prot. from Water
    {1,8,{8,6,6,10},0,{75,70,65,70},{4,4,4,2,4,4,4,0,4},{2,2,4,4}}, // Prot. from Earth
    {3,8,{15,12,12,12},0,{3,4,5,6},{12,8,8,4,8,8,12,10,12},{10,10,15,20}}, // Anti-Magic
    {2,1,{8,6,6,12},0,{0,0,0,0},{10,10,10,10,10,10,10,10,10},{3,3,3,3}}, // Dispel
    {2,1,{10,10,10,10},0,{10,20,30,40},{0,16,14,0,0,12,0,0,13},{12,12,18,24}}, // Magic Mirror
    {1,4,{8,6,6,10},5,{10,10,20,30},{10,10,5,5,0,5,5,10,5},{4,4,4,4}}, // Cure
    {4,8,{25,20,20,20},50,{0,40,80,160},{10,10,10,10,10,10,0,0,5},{50,50,60,120}}, // Resurrection
    {4,8,{20,16,16,16},45,{0,20,40,80},{0,0,0,0,16,0,0,0,0},{60,60,60,120}}, // Animate Dead
    {4,2,{30,25,25,25},1,{3,3,6,10},{0,0,0,20,16,12,0,0,0},{1,1,1,1}}, // Sacrifice
    {2,4,{8,6,6,10},0,{0,0,1,0},{10,5,5,0,0,3,3,5,5},{10,10,11,11}}, // Bless
    {2,2,{8,6,6,10},0,{0,0,1,0},{0,0,3,5,10,5,0,0,0},{10,10,11,11}}, // Curse
    {1,2,{8,6,6,10},0,{2,2,4,3},{0,0,0,10,5,5,10,5,5},{7,7,15,15}}, // Bloodlust
    {1,1,{8,6,6,10},0,{2,2,4,3},{6,6,4,8,2,6,4,4,2},{7,7,15,15}}, // Precision
    {2,4,{8,6,6,10},0,{2,2,4,3},{2,2,2,8,4,4,4,4,4},{7,7,15,15}}, // Weakness
    {1,8,{8,6,6,10},0,{2,2,4,3},{5,5,10,5,10,5,10,5,5},{7,7,15,15}}, // Stone Skin
    {4,1,{12,10,10,10},0,{3,3,4,4},{6,4,6,12,4,6,6,6,8},{7,7,15,15}}, // Disrupting Ray
    {5,4,{15,12,12,24},0,{2,3,4,3},{10,5,5,0,0,0,0,0,5},{8,8,16,16}}, // Prayer
    {1,4,{10,8,8,10},0,{1,1,2,2},{4,4,4,2,4,4,12,2,4},{1,1,2,2}}, // Mirth
    {1,8,{11,8,8,11},0,{1,1,2,2},{5,5,5,5,5,5,0,0,5},{1,1,2,2}}, // Sorrow
    {1,1,{9,6,6,9},0,{1,1,2,2},{4,6,4,4,2,2,4,4,2},{1,1,2,2}}, // Fortune
    {1,2,{8,6,6,8},0,{1,1,2,2},{4,4,4,6,8,4,4,2,4},{1,1,2,2}}, // Misfortune
    {3,1,{9,8,7,12},0,{2,2,3,2},{5,10,5,5,5,10,5,10,10},{5,5,10,10}}, // Haste
    {3,8,{9,8,7,14},0,{80,75,70,85},{5,10,10,10,5,5,5,5,10},{5,5,15,15}}, // Slow
    {3,2,{12,10,10,10},0,{5,6,7,8},{5,5,5,5,5,5,0,0,5},{1,1,1,1}}, // Slayer
    {2,2,{12,12,12,12},0,{50,100,150,200},{5,5,5,5,5,5,0,0,5},{10,10,20,30}}, // Frenzy
    {5,1,{0,0,0,0},0,{500,600,800,1000},{0,0,0,0,0,0,0,0,0},{75,75,75,75}}, // Titan's Lightning Bolt
    {2,1,{11,10,10,16},0,{1,1,2,1},{5,10,5,5,5,5,0,0,5},{20,20,30,30}}, // Counterstrike
    {5,2,{30,30,35,40},0,{0,0,1,2},{5,5,5,5,10,5,0,0,5},{60,60,60,60}}, // Berserk
    {5,1,{25,30,35,40},150,{250,500,1000,1500},{4,4,8,6,0,8,4,4,12},{25,25,50,100}}, // Hypnotize
    {3,4,{12,10,10,20},0,{0,0,0,0},{8,8,4,4,4,4,4,4,8},{1,1,1,1}}, // Forgetfulness
    {3,2,{20,16,16,16},0,{75,50,25,0},{4,6,2,12,4,4,4,6,8},{50,50,50,50}}, // Blind
    {3,4,{14,13,12,12},0,{0,0,0,0},{8,8,8,8,8,8,8,10,8},{20,20,20,20}}, // Teleport
    {1,2,{8,7,6,3},0,{0,0,0,0},{4,4,6,4,4,4,4,4,4},{1,1,1,1}}, // Remove Obstacle
    {4,4,{15,15,15,15},0,{4,5,6,7},{5,5,10,5,5,5,0,0,10},{20,20,40,50}}, // Clone
    {4,2,{15,16,18,20},0,{1,1,2,3},{0,0,0,16,0,12,0,0,12},{50,50,100,150}}, // Fire Elemental
    {5,8,{20,22,24,25},0,{1,1,2,3},{0,16,14,16,16,12,0,0,12},{50,50,100,150}}, // Earth Elemental
    {3,4,{14,15,16,18},0,{1,1,2,3},{0,16,14,0,0,12,0,0,12},{50,50,100,150}}, // Water Elemental
    {2,1,{12,13,15,17},0,{1,1,2,3},{0,0,14,0,16,0,0,0,12},{50,50,100,150}}, // Air Elemental
};

constexpr int milestones[][24]={
    {2,6,11,17,24,32,41,50,61,73,86,100,120,140,160,180,200,220,240,260,280,300},
    {2,7,12,17,24,32,41,50,60,70,80,90,100},
    {2,5,9,13,17,21,25,29,34,40,50,65,80,100,120,140,160,180,200,220,240,260,280,300},
    {2,6,11,17,23,30,35,40,45,50,55,60,65,70,80,85,90,95,100,120,140,160,180,200},
    {20,40,90,130,170,220,300,400,500,600,700,800,1000},
    {20,35,60,90,120,150,200,250,300,350,400,450,500,550},
    {3,7,12,17,24,32,41,50,61,73,86,100,120,140,160,180,200,220,240,260,280,300},
    {10,35,50,70,130,180,220,290,350,450,550,650,800,1000},
    {10,30,60,100},
    {4,13,28,40,65,85,110,150,200,250,300,350},
    {3,8,17,26,35,45,50,60,70,80,100,120,150,160,180,200,240,260,280,300},
    {2,6,11,17,24,32,41,50,60,70,80,90,100},
    {2,6,10,15,20,26,32,38,45,52,60,70,80,90,100,110,120,130,140,160,180,200,250},
};

int trainingTrack(int id)
{
    if (id>=30 && id<=33) return 30;
    return id>=66 && id<=69 ? 66 : id;
}

int target(int id,int level)
{
    if (level<0 || level>=24) return 0;
    switch (trainingTrack(id)) {
    case 11: case 13: case 27: case 28: case 47: return milestones[0][level];
    case 29: return milestones[1][level];
    case 30: return milestones[2][level];
    case 37: case 38: case 39: return milestones[3][level];
    case 41: return milestones[4][level];
    case 42: return milestones[5][level];
    case 43: case 44: case 45: case 46: return milestones[6][level];
    case 48: return milestones[7][level];
    case 49: case 50: case 51: case 52: return milestones[8][level];
    case 53: return milestones[9][level];
    case 54: return milestones[10][level];
    case 55: case 56: return milestones[11][level];
    case 66: return milestones[12][level];
    default: return 0;
    }
}

struct Forecast { const char* text; int icon,item; };
constexpr Forecast weeks[]={
    {"{Week of Magic}\n\nNothing special this week.",13,0},
    {"{Week of Magic}\n\nYour earth spells are stronger this week.",20,56},
    {"{Week of Magic}\n\nYour air spells are stronger this week.",20,50},
    {"{Week of Magic}\n\nYour water spells are stronger this week.",20,53},
    {"{Week of Magic}\n\nYour fire spells are stronger this week.",20,47},
    {"{Week of Magic}\n\nThis week, spells have a {15}% higher chance for critical strike.",9,19},
    {"{Week of Magic}\n\nThis week, critical spells deal {25}% more damage.",9,57},
    {"{Week of Magic}\n\nThis week, all spells deal less damage.",16,1},
    {"{Week of Magic}\n\nThis week, some spells cost less mana.",34,0},
    {"{Week of Magic}\n\nThis week, Magic Arrow deals double damage.",9,15},
    {"{Week of Magic}\n\nThis week, all your spells deal {+10%} damage.",33,0},
    {"Special Week of Magic\n\nThis week, Implosion spell will deal more damage.",9,18},
    {"{Week of Magic}\n\nYour earth spells are stronger this week.",20,56},
    {"Special Week of Magic\n\nThis week, Magic Arrow deals {TRIPLE} damage.",9,15},
    {"{Week of Magic}\n\nYour air spells are stronger this week.",20,50},
    {"{Week of Magic}\n\nThis week, Magic Arrow deals QUINTUPLE damage.",9,15},
    {"{Week of Magic}\n\nYour water spells are stronger this week.",20,53},
    {"{Week of Magic}\n\nThis week, Lightning Strike deals more damage.",9,17},
    {"{Week of Magic}\n\nYour fire spells are stronger this week.",20,47},
    {"{Week of Magic}\n\nThis week, Ice Bolt deals more damage.",9,16},
    {"{Week of Magic}\n\nNothing special this week.",13,0},
    {"{Week of Magic}\n\nThis week, Fireball deals more damage.",9,21},
    {"{Week of Magic}\n\nNothing special this week.",13,0},
    {"{Week of Magic}\n\nThis week, during combat all fire spells are available.",8,86},
    {"{Week of Magic}\n\nThis week, during combat all air spells are available.",8,87},
    {"{Week of Magic}\n\nThis week, during combat all earth spells are available.",8,89},
    {"{Week of Magic}\n\nThis week, during combat all water spells are available.",8,88},
    {"{Week of Magic}\n\nThis week, all summononing spells are twice as strong.",9,66},
    {"{Week of Magic}\n\nThis week, during combat you have a chance to block enemy spells.",9,34},
    {"{Week of Magic}\n\nThis week, during combat when you cast slow all your enemies will get -1 speed for the rest of the battle.",9,54},
    {"{Week of Magic}\n\nThis week, during combat when you cast haste all your troops will get +1 speed for the rest of the battle.",9,53},
    {"{Week of Magic}\n\nThis week, during combat all your troops are blessed.",9,41},
    {"{Week of Magic}\n\nThis week, during combat all your troops have Bloodlust cast on them.",9,43},
    {"{Week of Magic}\n\nThis week, during combat all your troops have Stone Skin cast on them.",9,46},
    {"{Week of Magic}\n\nThis week, during combat you have 1 extra cast.",33,0},
    {"{Week of Magic}\n\nYour Spell Power bonus from artifacts is doubled this week when in combat.",33,0},
    {"{Week of Magic}\n\nThis week, your current spell points are added to your magic damage.",34,0},
    {"{Week of Magic}\n\nThis week, when casting fire spells in combat you have a 25% chance your hero is able to cast again.",20,47},
    {"{Week of Magic}\n\nThis week, when casting water spells in combat you have a 25% chance your hero is able to cast again.",20,53},
    {"{Week of Magic}\n\nThis week, when casting earth spells in combat you have a 25% chance your hero is able to cast again.",20,56},
    {"{Week of Magic}\n\nThis week, when casting air spells in combat you have a 25% chance your hero is able to cast again.",20,50},
    {"Special Week of Magic\n\nThis week, during combat you have 2 extra casts.",33,0},
    {"Special Week of Magic\n\nThis week, all your spells deal +20% damage.",33,0},
    {"{Week of Magic}\n\nThis week, when in combat your spells deal +{5}% damage for every magic school your hero learned.",33,0},
    {"{Week of Magic}\n\nThis week, you get +{10} bonus spell points when engaging in combat.",34,0},
    {"{Week of Magic}\n\nThis week, you will deal +{1}% extra spell damage for every hero level.",33,0},
    {"{Week of Magic}\n\nThis week, you will fight with +{20} Magic Strength.",33,0},
};

void magicWeek(const Book& b,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseBegin || e.subject!=TurnSubjectSummary || !e.first || e.day<=1 || e.weekday!=1) return;
    if (e.step==0) {
        int n=b.roll(0,46);
        if (n==41 || (n>=11 && n<=21 && n%2)) n=b.roll(n,n+1);
        // Keep the published calendar. Free schools, double summons and
        // counterspell weeks are outside its draw table.
        if (n==27) n=44;
        if ((n>=23 && n<=26) || n==28 || n==43) n=0;
        r.forecast={1,n};
        if (e.interactive) r.step=1;
    } else if (e.step==1 && e.interactive && e.reply==1) {
        const auto& week=weeks[e.magicWeek];
        r.prompt.kind=PromptNotice; r.prompt.count=1;
        r.prompt.pictures[0].kind=week.icon; r.prompt.pictures[0].number=week.item;
        label(r.prompt.text,week.text);
    }
}

void spellDefinition(const Book& b,const SpellDefinition& e,SpellDefinitionResult& r)
{
    if (e.id>=70 || b.has("remagic")) return;
    const auto& s=spells[e.id];
    r.level=s.level; r.schools=s.schools; r.power=s.power;
    for (int i=0;i<4;++i) {
        r.cost[i]=s.costs[i]; r.effect[i]=s.effect[i]; r.value[i]=s.value[i];
    }
    std::copy_n(s.probability,9,r.probability);
    if (e.id==11 || e.id==13) r.damage=1;
    r.text=2;
}

int skillAt(int rank,int basic,int advanced,int expert,int master,int grand)
{
    int values[]={0,basic,advanced,expert,master,grand};
    return values[std::clamp(rank,0,5)];
}

struct Odds { int chance,power; };
Odds fortune(int luck,int rank,bool specialist,int level,bool complete)
{
    int p=skillAt(std::min(std::abs(luck),5),4,7,10,12,15);
    if (luck>5 && complete) p=std::min(luck,15)+10;
    return {p,150+10*std::max(0,luck-5)+skillAt(rank,10,15,20,25,30)+(specialist?10+level:0)};
}

struct Range { int low,high; };
Range volley(const Adventurer& h,int efficiency,int kind,int subject)
{
    int factor=1+h.career.skills[20]+h.worn[5]+h.worn[52]+h.worn[53]+h.worn[142]+(kind==1 || subject==146);
    int base=h.level+3*h.primary[0];
    return {percent((base+1)*factor,efficiency),percent((base+50)*factor,efficiency)};
}

struct Bolt { int base,multiplier; };
Bolt ray(const Adventurer& h)
{
    return {1+4*h.primary[2],1+h.career.skills[11]+h.worn[5]+h.worn[63]+h.worn[64]+
        3*(sets[Eagle].count(h.worn)==3)};
}

bool grandmage(const Adventurer& h) {return h.career.path==Mage && h.career.level==5;}

void training(const Book& b,const BattleTraining& e,BattleTrainingResult& r)
{
    const auto& h=e.leader;
    auto values=output(h,e.plan);
    r.shots=values.shots; r.efficiency=values.efficiency;
    if (h.career.skills[20] && h.worn[4] && !b.has("opening_artillery")) {
        auto n=volley(h,r.efficiency,e.specialtyKind,e.specialtySubject);
        r.volleyMin=n.low; r.volleyMax=n.high;
    }
    if (h.career.skills[11]) {
        auto n=ray(h);
        r.boltBase=n.base; r.boltTimes=n.multiplier;
    }
    r.omen=omen(h);
    if (grandmage(h) && b.roll(0,10)<=3+h.worn[73]+2*h.worn[74]+3*h.worn[138]) {
        int id=b.roll(15,23);
        if (e.knownDamage[id-15]) {
            r.foresight.spell=id;
            r.foresight.power=b.roll(10,100)+40*(h.worn[75]+h.worn[138]);
        }
    }
}

// Combat exposes physical slots. Convert once so the book, artifact sets
// and actual spell hits all use the same membership tests.
Adventurer spellLeader(const DamageTeam& team)
{
    Adventurer h={};
    h.hero=team.leader.hero; h.level=team.leader.level;
    h.specialty=team.leader.specialty; h.spellSpecialty=team.leader.spellSpecialty;
    h.human=team.human; h.career=team.career;
    for (int id:team.leader.worn) if (unsigned(id)<171) h.worn[id]=1;
    std::copy_n(team.victories,3,h.victories);
    std::copy_n(team.discoveries,6,h.discoveries);
    return h;
}

// Magic Arrow uses the highest school for the table rank and Earth
// for bonuses that apply to one school only.
int school(int id)
{
    if (unsigned(id)<70) for (int mask:{8,4,2,1}) if (spells[id].schools&mask) return mask;
    return 0;
}
int schoolSkill(int mask) {return mask==1?15:mask==2?14:mask==4?16:17;}
int orb(int mask) {return mask==1?79:mask==2?81:mask==4?82:80;}

int bestSchool(const Adventurer& h,int id,int terrain=0)
{
    int rank=0;
    for (int mask:{1,2,4,8}) if (spells[id].schools&mask) {
        rank=std::max(rank,h.career.skills[schoolSkill(mask)]);
        if (terrain&mask) rank=std::max(rank,3);
    }
    return rank;
}

int share(const Adventurer& h,int id,const SpellPower& p,int upgrade)
{
    auto w=h.worn;
    int n=100+15*(w[124]+w[128])+4*w[76]+6*w[77]+10*w[78];
    if (id==17) n+=25*w[106];
    if (id==19) n+=20*w[106];
    if (id==21) n+=35*w[127];
    if (id==22) n+=25*w[127];
    if (id==16 || id==20) n+=30*w[22];
    if (id==23) n+=30*w[28];
    if (id==18) n+=20*w[28];
    if (id==15) n+=25*(w[20]+w[26]);
    if (sets[Dragon].count(w)==6) n+=20;
    if (oneOf(id,{21,22,26,13,11}) && sets[Devil].count(w)>=4) n+=20;
    if (oneOf(id,{23,24,18}) && sets[Battle].count(w)>=4) n+=20;
    if (sets[Light].count(w)==6) n+=id==25?70:20;
    if (sets[Dark].count(w)==6) n+=id==24?70:20;
    if (sets[Angels].count(w)==6) n+=10;
    int orbs=sets[Orbs].count(w);
    n+=orbs==4?25:orbs==3?10:0;
    if (w[139]) n+=25+p.rings/3;
    if (grandmage(h) && p.mana>=percent(p.maximum,95)) n+=15;
    n+=h.discoveries[1];
    if (!id) return n;
    int skill=schoolSkill(school(id));
    if (h.specialty==skill) n+=15;
    n+=skillAt(h.career.skills[skill],0,0,0,10,25);
    if (id==15) n+=2*p.arrows;
    if (id==p.foresight.spell) n+=p.foresight.power;
    return n+upgrade;
}

Odds critical(const Adventurer& h,const Adventurer* other,const Officer& o,int week,bool shocked)
{
    auto s=h.career.skills,w=h.worn;
    int p=skillAt(s[7],0,0,0,5,10)+skillAt(s[8],3,4,5,7,10)+skillAt(s[18],6,8,10,15,20)+s[24]+2*s[25];
    int n=125+skillAt(s[7],0,0,0,10,20)+skillAt(s[8],6,8,10,15,20)+5*s[18]+skillAt(s[24],6,8,10,15,20)+5*s[25];
    p+=10*w[170]+5*sets[Tomes].count(w)+4*w[21]+6*w[22]+8*w[23]+15*w[24]+3*(w[48]+w[46])+15*w[135];
    n+=20*w[170]+5*w[27]+10*w[28]+15*w[29]+20*w[30]+20*w[135];
    if (sets[Fortune].count(w)>=3) p+=10;
    if (week==5) p+=15;
    if (week==6) n+=25;
    if (sets[Dragon].count(w)>=4) p+=5;
    if (sets[Dragon].count(w)>=5) n+=20;
    if (sets[Light].count(w)>=4) { p+=5; n+=10; }
    if (sets[Dark].count(w)>=4) n+=10;
    if (sets[Angels].count(w)>=4) { p+=5; n+=5; }
    if (sets[Orbs].count(w)>=2) n+=10;
    if (sets[Magus].count(w)>=2) n+=10;
    if (sets[Magus].count(w)==3) { p+=h.victories[1]/2; n+=h.victories[1]/2; }
    if ((o.master && o.path==4) || o.inherited==4) p+=15;
    if (o.master && o.path==14) p+=10;
    if (shocked) { p+=10; n+=20; }
    if (other) {
        n-=rankValue(26,other->career.skills[26]);
        int veil=sets[Veil].count(other->worn);
        p-=5*veil; n-=gradeValue(veil,5,10,20);
    }
    if (h.specialty==7) {
        p=(p+h.level)*3/2;
        n=(n-100)/2+100+std::max(0,p-100);
    } else if (h.specialty==18) {p+=10; n+=10;}
    if (h.spellSpecialty==57) {n=(n+h.level-100)*2+100; p/=2;}
    return {p+h.discoveries[2],n+h.discoveries[3]};
}

void spellShare(const Book& b,const SpellShare& e,SpellShareResult& r)
{
    r.percent=share(e.leader,e.spell,e.power,enabled(b,SpellTrainer)?e.upgrade:0);
    Odds hit=critical(e.leader,e.battle && e.opposed?&e.other:nullptr,e.officer,e.week,e.battle && e.shocked);
    r.chance=hit.chance; r.power=hit.power;
}
