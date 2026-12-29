// One row per secondary skill, then one per faction.
struct SkillWeight { int points[3], track; };
constexpr SkillWeight careers[28] = {
    {{3,3,7},4},
    {{7,2,2},1},
    {{3,2,6},4},
    {{2,2,8},4},
    {{2,2,6},4},
    {{4,2,7},4},
    {{6,4,3},1},
    {{1,7,3},2},
    {{4,6,3},2},
    {{6,3,4},1},
    {{6,4,3},1},
    {{3,4,6},4},
    {{4,4,4},0},
    {{4,2,6},4},
    {{2,6,3},2},
    {{2,6,3},2},
    {{2,6,3},2},
    {{1,7,2},2},
    {{3,7,3},2},
    {{7,3,2},1},
    {{6,3,3},1},
    {{2,3,6},4},
    {{8,1,1},1},
    {{7,1,2},1},
    {{4,7,2},2},
    {{1,8,2},2},
    {{6,4,3},1},
    {{2,2,6},4},
};
constexpr int hometown[9][32] = {
    {2,2,6,6,10,10,6,4,2,3,4,6,0,6,2,3,3,2,1,4,4,6,3,4,2,2,3,6,30,30,20,20},
    {3,5,9,10,8,5,2,3,4,3,3,7,0,4,1,2,3,3,3,4,1,6,3,5,2,1,4,8,25,35,15,25},
    {8,4,7,3,6,6,2,5,4,1,4,6,0,6,2,5,4,2,3,1,1,8,2,2,6,5,4,5,20,15,30,35},
    {5,2,8,9,10,7,5,3,2,1,6,4,2,5,4,1,1,3,1,5,4,5,6,4,1,2,4,2,30,20,30,20},
    {3,4,10,7,7,5,0,4,4,6,4,6,8,3,1,2,1,5,1,2,2,4,10,0,2,2,1,8,50,5,30,15},
    {4,1,6,9,6,6,5,5,2,2,4,6,0,10,2,4,2,4,1,6,4,4,4,4,1,4,3,3,30,30,30,10},
    {5,5,10,8,3,8,5,2,1,3,4,4,0,8,3,3,1,3,1,3,6,4,5,4,2,2,5,4,45,25,15,15},
    {10,1,6,7,6,5,3,4,3,3,1,9,0,5,2,2,5,3,4,2,1,6,4,5,2,2,3,8,20,35,20,25},
    {3,3,6,5,6,6,2,4,3,1,3,5,3,6,4,4,4,4,3,1,3,9,4,4,3,4,4,5,25,25,25,25},
};

enum Path { Warrior=1, Mage=2, Battlemage=3, Explorer=4, Hunter=5, Druid=6 };
constexpr const char* pathName[]={"Unchosen","Warrior","Mage","Battlemage","Adventurer","Hunter","Druid"};
constexpr const char* rankName[]={"","Basic","Advanced","Expert","Master","Grandmaster"};
constexpr int regalia[3][3]={{161,162,169},{163,168,165},{164,166,167}};

bool explorer(int hero)
{
    return oneOf(hero,{3,8,15,23,27,29,43,47,48,60,69,70,78,79,84,85,91,94,106,109,122,123,124,142,143});
}

std::array<int,3> affinity(int hero)
{
    if (hero==4) return {-7,0,7};
    if (hero==9) return {5,0,-5};
    if (hero==107 || hero==108) return {1,1,0};
    if (oneOf(hero,{35,59,61,77,95,120,137,139})) return {6,-4,0};
    if (oneOf(hero,{69,70,78,79})) return {2,-4,2};
    return {};
}

string title(int path,int level)
{
    if (path==Battlemage || path==Hunter || path==Druid || !path) return pathName[path];
    return string(rankName[level])+" "+pathName[path];
}

constexpr const char* careerBenefits[]={
    "Learn skills to reach a Master threshold. A second Master track opens a mixed class.",
    "Warriors train stronger troops and gain a chance of physical critical hits.",
    "Mages get extra casts and reduce incoming spell damage. Grandmasters gain foresight and channeling.",
    "Battlemages train troops, gain an extra cast and strengthen opening spells.",
    "Adventurers plunder sites and travel farther. Grandmasters attract recruits each week.",
    "Hunters combine training and plunder. Their opening volley and spell defenses help against enemy heroes.",
    "Druids get an extra cast, heal survivors and carry lasting enchantments into the next battle."
};

struct Standing { int path=0, level=0; };
Standing standing(int chosen, const int* points, int master, int grand)
{
    Standing result;
    for (int i=0;i<3;++i)
        if ((chosen&(1<<i)) && points[i]>=master) {
            result.level=!result.path && points[i]>=grand ? 5 : 4;
            result.path|=1<<i;
        }
    return result;
}

bool warfareSkill(int i)
{
    return i==skill::ballistics || i==skill::artillery || i==skill::firstAid;
}

// The three machine proficiencies mirror one rank. Artillery owns its
// career weight and saved promotion, whichever icon the player selected.
int careerSkill(int id,bool joined)
{
    return joined && warfareSkill(id) ? int(skill::artillery) : id;
}

// A sheet projects the persisted choice without accepting a promotion.
// A command may advance to a compatible path, or record a delay.
void career(const Book& b,int hero,const char* name,int level,int limit,const int* ranks,
            const ClassFacts& facts,ClassInfo& info,HeroCommandResult* command=nullptr,
            bool interactive=false,int answer=0)
{
    static constexpr int limits[]={10,20,35,58};
    for (int i=0;i<4;++i)
        info.thresholds[i]=limit<10?limits[i]:b.measure("advanced_classes",Metric::Limit,limits[i],
            i+2,0,i?info.thresholds[i-1]+1:1,997+i);
    const int master=info.thresholds[2], grand=info.thresholds[3];
    const auto bias=affinity(hero);
    const bool joined=b.has("warfare");
    const int machines=std::max({ranks[skill::ballistics],ranks[skill::artillery],ranks[skill::firstAid]});
    const int tribute=facts.commander==16 ? facts.kills/25 : 0;
    int allowance=0;
    if (enabled(b,EasierClasses))
        allowance=b.measure("advanced_classes",Metric::Reward,0,0,level,0,100);
    const int badge=facts.equipped[item::badgeOfCourage]>0;
    info.shares[6]=allowance;
    info.shares[7]=enabled(b,EasierClasses)?b.measure("advanced_classes",Metric::Reward,0,0,100,0,100):0;
    info.shares[8]=badge;
    for (int i=0;i<3;++i) {
        int base=bias[i]+tribute;
        info.shares[i]=base;
        for (int id=0;id<28;++id) {
            if (careerSkill(id,joined)!=id) continue;
            const int rank=joined && id==skill::artillery ? machines : ranks[id];
            if (!rank) continue;
            base+=careers[id].points[i];
            if (rank>=4 && careers[id].track==(1<<i)) info.shares[i+3]+=2;
        }
        bool complete=true;
        for (int piece:regalia[i]) complete&=facts.equipped[piece]>0;
        info.points[i]=std::min(10000,base+info.shares[i+3]+allowance+badge+5*complete);
    }

    // Only the class active before this level may unlock its higher offers.
    const Standing before=standing(facts.chosen,info.points,master,grand);
    for (int i=0;i<28;++i) {
        const int track=careers[careerSkill(i,joined)].track;
        info.permitted[i]=ranks[i]>=3 && ranks[i]<5 && (enabled(b,OpenMastery) ||
            ((!track || (track&before.path)) && ranks[i]<before.level));
    }
    int chosen=facts.chosen;
    if (command && !facts.wait) {
        const bool manual=enabled(b,ChooseCareer) && facts.human;
        int preferred=0, score=0;
        for (int path:{Warrior,Mage,Explorer,Battlemage,Hunter,Druid}) {
            if (chosen==path || (path&chosen)!=chosen) continue;
            const auto option=standing(path,info.points,master,grand);
            if (option.path!=path) continue;
            // Keep a Grandmaster's specialty, otherwise favor two compatible tracks.
            int weight=option.level==5 ? 50000 : 0;
            string line=title(path,option.level);
            for (int i=0;i<3;++i)
                if (path&(1<<i)) {
                    weight+=10001+info.points[i];
                    line+=" "+to_string(info.points[i])+"/"+to_string(master);
                }
            if (weight>score) {
                preferred=path;
                score=weight;
            }
            if (manual && interactive) {
                auto& row=command->choices[command->count++];
                row.path=path;
                label(row.label,line);
            }
        }
        if (!manual && preferred && before.level!=5) chosen=preferred;
        if (command->count) {
            for (int delay:{2,5,1000,1}) {
                auto& row=command->choices[command->count++];
                row.delay=delay;
                label(row.label,delay==1000?"Keep this choice permanently":
                    delay==1?"Ask next level":"Wait "+to_string(delay)+" levels");
            }
            command->cancel=command->count-1;
            if (answer==0) {
                command->action=CommandChoose;
                label(command->prompt,string(name)+", choose a career.");
            } else if (answer>0 && answer<=command->count) {
                auto& row=command->choices[answer-1];
                if (row.path) chosen=row.path;
                command->delay=row.delay;
            } else command->action=CommandPass;
        }
    }
    const auto current=standing(chosen,info.points,master,grand);
    info.chosen=chosen;
    info.path=current.path;
    info.level=current.level;
    info.promoted=current.level>facts.standing || (current.path&~facts.path);
    info.oldIcons=enabled(b,ClassicIcons);
    if (info.path) label(info.title,title(info.path,info.level));
    else if (explorer(hero)) {
        static constexpr const char* names[]={
            "Chaplain","Pathfinder","Seeker","Apostate","Doomed","Outlaw","Raider","Wanderer","Enchanter"
        };
        label(info.title,names[facts.profession/2]);
    }
    string summary=string(name)+" - "+title(chosen,current.level)+"\n";
    for (int i=0;i<3;++i)
        summary+=string(pathName[1<<i])+" "+to_string(info.points[i])+"  ";
    summary+="\nMaster "+to_string(master)+"   Grandmaster "+to_string(grand);
    label(info.heading,summary+"\n\n"+careerBenefits[info.path]);
    label(info.notice,summary);
}

// Enumerate distinct legal offers. Warfare consumes a single slot and
// appears at most once even when the hero knows all three components.
struct Offers {
    const HeroLevel& e;
    HeroLevelResult& r;
    int used=0, machine;
    explicit Offers(const HeroLevel& input, HeroLevelResult& output):e(input),r(output),
        machine(warfareSkill(e.representative)?e.representative:int(skill::artillery))
    {
        bool learned=false;
        for (int id=0;id<28;++id) {
            if (!e.ranks[id]) continue;
            if (e.warfare && warfareSkill(id)) {
                if (learned) continue;
                learned=true;
                if (!e.ranks[machine]) machine=id;
            }
            ++used;
        }
        if (e.warfare && !learned && e.forbidden[machine])
            for (int id:{skill::ballistics,skill::artillery,skill::firstAid})
                if (!e.forbidden[id]) {machine=id; break;}
    }
    int representative(int id) const
    {
        return e.warfare && warfareSkill(id) ? machine : id;
    }
    bool legal(int id) const
    {
        if (id!=representative(id) || e.levels[id]>=3 || e.ranks[id]>=5) return false;
        if (!e.ranks[id] && (used>=e.limit || e.forbidden[id])) return false;
        for (int offered:r.options)
            if (representative(offered)==id) return false;
        return true;
    }
};

int weighted(const Book& b,const int* weights,int count)
{
    int total=0;
    for (int i=0;i<count;++i) total+=weights[i];
    if (!total) return -1;
    int ticket=b.roll(1,total);
    for (int i=0;i<count;++i)
        if ((ticket-=weights[i])<=0) return i;
    return -1;
}

constexpr int tracks[28]={1,0,1,1,1,1,0,2,2,0,0,1,0,1,2,2,2,2,1,0,0,1,0,0,2,2,2,0};
void identity(const Book& b,const ClassIdentity& e,ClassIdentityResult& r)
{
    static constexpr const char* names[]={
        "Knight","Chaplain","Cleric","Ranger","Pathfinder","Druid","Duke","Alchemist","Wizard",
        "Demonologist","Apostate","Heretic","Ghoul","Doomed","Necromancer","Overlord","Outlaw",
        "Warlock","Barbarian","Raider","Hexer","Beastmaster","Wanderer","Witch","Elementalist",
        "Planeswalker","Enchanter"
    };
    if (e.ability==0 && unsigned(e.subject)<28) r.path=tracks[e.subject];
    else if (e.ability==3) r.path=2;
    else r.path=oneOf(e.ability,{1,4,6,7}) ? 0 : 1;
    if (b.has("advanced_classes") && explorer(e.hero)) r.path=1;
    r.removeBook=e.ability==0 && e.subject==skill::firstAid;
    label(r.name,names[3*(e.profession/2)+r.path]);
}

void threeChoices(const Book& b,const HeroLevel& e,HeroLevelResult& r)
{
    if (e.solo || e.third || e.banked || (e.career && !e.started && !e.setup)) return;
    if (e.phase!=(e.career && e.started ? HeroLevelPhasePrepare : HeroLevelPhaseAward)) return;
    static constexpr int rates[12][7]={
        {3,3,3,3,3,2,3}, {2,4,3,3,3,3,2}, {1,2,4,5,2,2,4},
        {4,3,3,2,3,3,2}, {2,2,4,4,2,3,3}, {3,2,4,3,3,2,3},
        {5,3,2,2,3,3,2}, {1,5,3,3,3,2,3}, {2,3,3,4,2,4,2},
        {3,3,1,1,6,4,2}, {2,2,2,2,4,4,4}, {1,1,3,3,2,4,6}
    };
    static constexpr int signature[]={6,4,24,23,2,26,1,18,7,19,9,14,12,21,17,22,13,25,20,3,15,27,0,16,10,11,8};
    static constexpr int excluded[]={18,8,19,14,10,20,14,27,22,16,9,27,13,16,9,15,16,9,21,16,23,14,26,1,26,19,27};
    const int faction=e.profession/2, profile=3*faction+e.path;
    int weights[7];
    for (int i=0;i<7;++i) weights[i]=rates[faction][i]+rates[9+e.path][i];
    Offers offers(e,r);
    auto allowed=[&](int id) {
        if (!offers.legal(id)) return false;
        if (e.ranks[id]) return true;
        return id!=offers.representative(excluded[profile]) && !(id==skill::navigation && e.land && !e.career) &&
            !(id==skill::necromancy && faction!=4) && !(id==skill::leadership && faction==4);
    };
    r.action=HeroLevelActionChoices;
    r.primary=weighted(b,weights,4);
    // Each slot has a different preference. A failed search draws nothing.
    static constexpr int priority[][4]={{2,1,0,-1},{1,0,2,-1},{0,1,2,-1}};
    const int own=offers.representative(signature[profile]);
    int probability=b.measure("third_class",Metric::Chance,0);
    if (allowed(own) && probability && b.roll(1,10000)<=probability) r.options[0]=own;
    int count=0;
    for (int slot=0;slot<3;++slot) {
        if (r.options[slot]<0)
            for (int tier:priority[slot]) {
                int pool[28]={};
                const int group=tier==0 ? weighted(b,weights+4,3) : -1;
                for (int id=0;id<28;++id)
                    if ((group<0 || group==tracks[id]) && e.levels[id]==std::max(0,tier) && allowed(id))
                        pool[id]=1;
                int id=weighted(b,pool,28);
                if (id<0) continue;
                r.options[slot]=id;
                break;
            }
        if (r.options[slot]<0) break;
        ++count;
    }
    if (!e.human && count) {
        int desirability[3]={};
        for (int i=0;i<count;++i) {
            int id=r.options[i];
            desirability[i]=weights[4+tracks[id]]+e.ranks[id]+(id==own ? 6 : 0);
        }
        r.selected=weighted(b,desirability,count);
    }
}

void threeTitles(const Book&, const HeroSheet& e, HeroSheetResult& r)
{
    if (e.view!=SheetLevel || e.places!=3) return;
    label(r.news,string(e.hero)+" has gained a level!");
    label(r.level,"Level "+to_string(e.level)+(e.level<e.cap?" / "+to_string(e.cap):""));
    label(r.primary,string(e.primary)+" +1");
    label(r.profession,e.profession);
    label(r.offers,e.offers ? "Choose a skill" : "No available skills");
    label(r.heroHint,"Right-click for hero details.");
    label(r.skillHint,"Click to learn. Right-click for details.");
}

void prepareCareer(const Book& b,const HeroLevel& e,HeroLevelResult& r)
{
    if (e.third || e.banked) return;
    r.action=HeroLevelActionPrepare;
    r.primary=e.primary;
    r.options[0]=r.options[1]=-2; // Both stay with the game unless replaced.
    if (e.hero==25 && e.level==50 && e.room[2]>=2) {
        r.gains[2]=2;
        label(r.notice,"Uland reaches level 50, gaining two Spell Power and double Cure mastery.");
    }
    if (b.has("third_class") && !e.solo) return;
    if (explorer(e.hero) && e.started) {
        const auto& weights=hometown[e.hero/16];
        r.primary=weighted(b,weights+28,4);
        Offers offers(e,r);
        bool improving=false;
        for (int id=0;id<28;++id) improving|=e.ranks[id] && offers.legal(id);
        for (int slot=improving;slot<2;++slot) {
            int pool[28]={};
            // Use the best allowed town weight for a joined skill, matching
            // the standard two-offer draw without giving it three tickets.
            for (int id=0;id<28;++id) {
                const int key=offers.representative(id);
                if (!e.forbidden[id] && !e.ranks[key] && offers.legal(key))
                    pool[key]=std::max(pool[key],weights[id]);
            }
            int draw=weighted(b,pool,28);
            if (draw>=0) r.options[slot]=draw;
        }
    } else if (!explorer(e.hero) && e.level>=15 && e.profession%2) {
        if (r.primary<2 && b.roll(1,3)==1) r.primary=b.roll(2,3);
        if (r.primary==3 && chance(b,25)) r.primary=2;
    }
}
