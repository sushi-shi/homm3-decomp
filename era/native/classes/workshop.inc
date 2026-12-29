// Smith (0..11) and enchanter (12..23). The same quote drives both
// the requirement display and purchase after taking a fresh snapshot.
struct Grade {
    int price[7];
    std::initializer_list<Entry> needs;
    int efficiency;
};
struct Blueprint { const char *name,*effect; Grade grades[3]; };
constexpr Blueprint designs[]={
    {"Artificial Glory","Ballista morale and extra actions in the opening round.",{
        {{15,0,15,0,0,0,6000},{{6,1}},0},
        {{15,2,15,2,2,2,10000},{{6,2},{7,2}},10},
        {{15,3,15,3,3,3,20000},{{6,3},{7,3},{2,3}},10},
    }},
    {"Additional Shot","Additional ballista shots each turn.",{
        {{5,5,5,5,5,5,10000},{{11,1}},0},
        {{5,5,5,5,5,5,15000},{{11,2},{1,2}},0},
        {{5,5,5,5,5,5,20000},{{11,3},{1,3},{24,3}},10},
    }},
    {"Crippling Blow","Ballista hits reduce attack, defense, speed and eventually health.",{
        {{5,5,5,5,5,5,15000},{{10,1}},0},
        {{10,5,10,5,5,5,20000},{{10,2},{3,2}},0},
        {{15,5,15,5,5,5,30000},{{10,3},{3,3},{16,3}},10},
    }},
    {"Supply Cart","Increases movement and first round speed. May restore mana.",{
        {{5,5,5,5,5,5,10000},{{26,1}},0},
        {{5,10,5,10,10,10,15000},{{26,2},{11,2}},10},
        {{20,15,20,15,15,15,30000},{{26,3},{11,3},{15,3}},25},
    }},
    {"Goblin Support","Goblins return with loot or recruits after combat.",{
        {{5,5,5,5,5,5,10000},{{9,1}},5},
        {{10,10,10,10,10,10,15000},{{9,2},{17,2}},10},
        {{10,10,10,10,10,10,25000},{{9,3},{17,3},{5,3}},25},
    }},
    {"Enhanced Arrows","Increases damage for troops supplied by the cart.",{
        {{15,0,0,15,0,5,10000},{{8,1}},0},
        {{20,0,0,20,5,5,15000},{{8,2},{20,2}},10},
        {{20,5,5,20,5,5,20000},{{8,3},{20,3},{0,3}},25},
    }},
    {"Improved Tent","Increases healing. The ultimate tent can heal twice each round.",{
        {{0,1,0,1,1,10,8000},{{23,1}},5},
        {{0,2,0,2,2,10,10000},{{23,2},{25,2}},10},
        {{0,5,0,5,5,10,20000},{{23,3},{25,3},{4,3}},15},
    }},
    {"Heal Capacity","Increases tent capacity and rescues more survivors.",{
        {{5,0,5,0,10,0,6000},{{18,1}},10},
        {{10,0,10,0,15,0,10000},{{18,2},{13,2}},10},
        {{10,0,10,0,20,0,15000},{{18,3},{13,3},{6,3}},25},
    }},
    {"Treatment","Recover gold for treatment. May grant a permanent improvement.",{
        {{0,3,0,3,3,3,10000},{{13,1}},5},
        {{0,5,0,5,5,5,15000},{{13,2},{16,2}},10},
        {{5,10,5,10,10,10,25000},{{13,3},{16,3},{9,3}},25},
    }},
    {"Fortification","Improves machine health, defense and efficiency.",{
        {{10,0,20,0,0,0,5000},{{20,1}},0},
        {{15,0,20,0,0,0,10000},{{20,2},{21,2}},10},
        {{20,0,20,0,0,0,15000},{{20,3},{21,3},{17,3}},0},
    }},
    {"Maintainability","Recovers lost machines. First grade costs 300 movement per machine.",{
        {{10,0,0,0,0,0,10000},{},0},
        {{10,0,10,0,0,0,15000},{{2,2},{19,2}},10},
        {{10,5,10,5,5,5,20000},{{2,3},{19,3},{18,3}},20},
    }},
    {"Versatility","Deploys extra machines, especially at creature banks.",{
        {{10,3,10,3,0,0,10000},{{0,2}},0},
        {{10,5,10,5,0,0,15000},{{0,2},{8,2}},10},
        {{20,10,20,0,0,0,20000},{{0,3},{8,3},{1,3}},25},
    }},
    {"Exploding Arrow","Ballista arrows explode, damaging nearby troops.",{
        {{0,0,0,15,10,0,10000},{{15,1}},0},
        {{0,10,0,15,10,0,15000},{{15,2},{22,2}},0},
        {{5,10,2,15,10,5,20000},{{15,3},{22,3},{11,3}},-10},
    }},
    {"Magic Arrow","Adds spell power to ballista damage and enables spell criticals.",{
        {{0,10,0,0,0,5,10000},{{25,1}},0},
        {{0,10,0,5,5,5,15000},{{25,2},{5,2}},0},
        {{0,15,0,10,10,10,20000},{{25,3},{5,3},{10,3}},25},
    }},
    {"Spell Trigger","May cast a direct damage spell on the target.",{
        {{0,10,0,10,10,10,5000},{{4,1}},0},
        {{0,15,0,15,15,15,10000},{{4,2},{26,2}},0},
        {{10,15,10,15,15,15,15000},{{4,3},{26,3},{14,3}},25},
    }},
    {"Booby trap","Attackers can trigger a trap when destroying the cart or other machines.",{
        {{15,0,10,5,0,0,10000},{{22,1}},10},
        {{10,5,10,10,5,5,10000},{{22,2},{18,2}},15},
        {{15,5,10,15,5,5,15000},{{22,3},{18,3},{3,3}},30},
    }},
    {"Replenish SP","Recovers mana after combat. Ultimate level can exceed normal maximum.",{
        {{5,5,5,5,5,5,5000},{{19,1}},5},
        {{5,5,5,5,5,5,10000},{{19,2},{7,2}},10},
        {{5,10,5,10,10,10,20000},{{19,3},{7,3},{27,3}},25},
    }},
    {"Fire Arrow","Ranged attacks can set enemy stacks on fire.",{
        {{10,5,5,10,5,5,15000},{{14,1}},0},
        {{20,5,5,20,5,5,20000},{{14,2},{2,2}},0},
        {{20,10,10,20,10,10,25000},{{14,3},{2,3},{20,3}},0},
    }},
    {"Herbalism","Healing removes negative effects and boosts statistics.",{
        {{5,5,5,5,5,5,10000},{{27,1}},5},
        {{7,7,7,7,7,7,15000},{{27,2},{24,2}},10},
        {{10,10,10,10,10,10,20000},{{27,3},{24,3},{26,3}},25},
    }},
    {"Overheal","Healing can increase the original number of creatures.",{
        {{2,2,2,2,2,2,15000},{{21,1}},5},
        {{2,5,2,5,5,5,20000},{{21,2},{9,2}},10},
        {{2,10,2,10,10,10,25000},{{21,3},{9,3},{8,3}},25},
    }},
    {"Life Aura","Increases the health of living troops.",{
        {{0,5,10,5,5,5,15000},{{16,1}},0},
        {{10,10,15,10,10,10,20000},{{16,2},{23,2}},10},
        {{10,15,10,15,15,15,25000},{{16,3},{23,3},{21,3}},25},
    }},
    {"Shield Enchantment","Protects machines, then the whole army, with shields.",{
        {{0,3,0,2,2,5,6000},{{17,1}},5},
        {{0,5,0,5,5,5,8000},{{17,2},{0,2}},10},
        {{0,7,0,7,7,10,15000},{{17,3},{0,3},{19,3}},15},
    }},
    {"Magic Resistance","Protects machines from damaging spells.",{
        {{5,5,5,5,5,5,6000},{},5},
        {{10,5,10,5,5,5,10000},{{24,2},{6,2}},10},
        {{10,10,10,10,10,10,15000},{{24,3},{6,3},{13,3}},20},
    }},
    {"Resistance Aura","Machines protect adjacent troops and improve attack and defense.",{
        {{5,7,5,7,7,7,10000},{{5,1}},0},
        {{10,10,10,10,10,10,15000},{{5,2},{15,2}},10},
        {{10,5,10,5,5,5,20000},{{5,3},{15,3},{22,3}},25},
    }},
};

namespace cell {
enum {
    gold,experience,distance,chanceSpent,shots,summons,machines,strength,
    armorSpent,risen,rescued,machineCalled,regenerated,extraTurn,machineHero,
    equipment,orderActor,extraOrders,firedVolley
};
enum { physicalWard=1, magicWard=2, cripplingShift=2, cripplingMask=12, stoneHit=16 };
}

bool machine(int id) { return id>=145 && id<=148; }
int gradeValue(int grade,int first,int second,int last)
{
    return grade==3?last:grade==2?second:grade==1?first:0;
}

struct MachineValues { int shots,efficiency; };
MachineValues output(const Adventurer& h,const Engineering& plan)
{
    auto s=h.career.skills;
    auto v=plan.levels;
    int rate=100+5*s[10]+plan.maintained+plan.resisted+efficiencyBonus(h);
    for (int i=0;i<24;++i)
        if (v[i]>0) rate+=designs[i].grades[v[i]-1].efficiency;
    if (v[9]==3) rate+=5*(s[10]+s[20]+s[27]);
    for (int id:{45,42,61,65}) if (h.worn[id]) rate+=10;
    constexpr int volley[]={1,1,2,2,3,4};
    int count=volley[s[20]]+v[1];
    if (h.worn[142]) { rate+=15; ++count; }
    if (oneOf(h.hero,{6,97,54})) count+=1+std::min(5,h.level/20);
    rate-=5*count;
    if (h.hero==81) {
        auto bonus=[](int value){return value>=395?3:value>=295?2:value>=195?1:0;};
        rate+=14+h.level;
        rate-=5*bonus(rate);
        count+=bonus(rate);
    }
    return {count,std::clamp(rate,1,2000)};
}

bool trained(const int* skills,const Grade& grade)
{
    for (auto need:grade.needs)
        if (skills[need.id]<need.rank) return false;
    return true;
}

void workshopLesson(const Book& b,const HeroLevel& e,EquipmentLesson& r)
{
    auto levels=e.plan.levels;
    if (e.human) {
        const auto& text=b.text.advanced_classes.workshop;
        int n=sets[Honor].count(e.leader.worn);
        if (n<2) return;
        if (chance(b,n==4?50:20)) {
            int id=b.roll(0,23), old=levels[id];
            if (!old || (old==1 && chance(b,50))) {
                r.upgrade={id,old,old+1};
                label(r.note,text.honorUpgrade(str::upgrade{designs[id].name},num::level{old+1},
                                                str::effect{designs[id].effect}));
            }
        }
        if (n>=3 && chance(b,25)) {
            r.primary=b.roll(1,4);
            label(r.praise,text.honorSkill());
        }
    } else if (e.level>5 && e.level<=50) {
        for (int i=0;i<e.level;++i) {
            int id=b.roll(0,23);
            if (!levels[id] && trained(e.leader.career.skills,designs[id].grades[0])) {
                r.upgrade={id,0,1};
                break;
            }
        }
    }
}

int refill(const Adventurer& h,const Engineering& plan,int mana,int maximum)
{
    if (!h.worn[5] && !h.worn[19]) return 0;
    int grade=plan.levels[16];
    int gain=(h.worn[5]?2:0)+(h.worn[19]?5:0)+gradeValue(grade,5,10,30)+(plan.levels[3]==3?20:0)
        +output(h,plan).efficiency/20-5;
    return std::max(0,std::min(gain,(grade==3?std::max(maximum,999):maximum)-mana));
}

int healing(const Adventurer& h,const Engineering& plan,const Officer* o)
{
    int rank=h.career.skills[27];
    int n=rank?rankValue(27,rank)+h.level*(h.level<25?8:12):20;
    if (h.specialty==27) n=percent(n,110+h.level);
    if (o && passive(*o,1)) n+=percent(o->level*5,o->traits[6]);
    n=percent(n,100+gradeValue(plan.levels[6],25,50,50));
    return percent(n,output(h,plan).efficiency);
}

string machineCard(const Book& b,const GearDetails& g,int index,const StackDescription* battle)
{
    const auto& report=b.text.advanced_classes.workshop;
    auto m=output(g.leader,g.plan);
    const num::efficiency efficiency{m.efficiency};
    string text;
    if (!index) text=report.ballistaReport(efficiency,num::shots{m.shots});
    else if (index==1) text=report.cartReport(efficiency,num::mana{refill(g.leader,g.plan,g.mana,g.maximum)});
    else if (index==2) {
        if (battle) {
            int high=healing(g.leader,g.plan,battle->commanded?&battle->officer:nullptr);
            text=report.tentInBattle(efficiency,num::low{high/2},num::high{high},num::remaining{battle->capacity});
        } else text=report.tentReport(efficiency,num::healed{g.healed});
    } else text=report.catapultReport(m.efficiency);
    for (int i=0;i<6;++i) {
        int id=index*3+i%3+(i>=3?12:0);
        int level=g.plan.levels[id];
        text+=string("\n")+(level?"{":"")+designs[id].name+" "+to_string(level)+(level?"}":"");
    }
    return text;
}

void inspect(const Book& b,const HeroCommand& e,HeroCommandResult& r)
{
    int index=e.slot-13;
    if (e.phase!=CommandStart || !e.right || e.artifact.packed || !e.artifact.gear.present ||
            index<0 || index>3 || e.artifact.item!=(index==3?3:index+4)) return;
    r.action=CommandNotice;
    label(r.prompt,string(e.description)+"\n\n"+machineCard(b,e.artifact.gear,index,nullptr));
}

void describeStack(const Book& b,const StackDescription& e,StackDescriptionResult& r)
{
    if (e.commander) {
        const auto& o=e.officer;
        if (o.path<0 || o.path>29) return;
        const auto& officers=b.text.advanced_classes.officers;
        const auto& heading=o.master?officers.masterReport:officers.classReport;
        string text=heading(str::path{officerNames[o.path]},num::credits{o.kills},num::maximum{o.maximum})+
            "\n"+abilities[o.path];
        if (o.inherited>0 && o.inherited<29) text+="\n"+string(abilities[o.inherited]);
        for (int i=0;i<9;++i) if (passive(o,i)) text+="\n"+string(passives[i]);
        if (e.spell[0]) text+="\n"+string(e.spell);
        if (e.chance) text+="   Chance "+to_string(e.chance)+"%";
        if (e.distance) text+="   Distance "+to_string(e.distance);
        label(r.text,text);
    } else if (e.gear.present && machine(e.stack.unit)) {
        constexpr int order[]={3,0,2,1};
        label(r.text,machineCard(b,e.gear,order[e.stack.unit-145],&e));
    }
}

void change(WindowResult& v,int item,int op,int value=0,const string& text={})
{
    if (v.count>=int(std::size(v.changes))) return;
    auto& c=v.changes[v.count++];
    c.item=item; c.op=op; c.value=value;
    label(c.text,text);
}
void writeText(WindowResult& v,int item,const string& s) { change(v,item,WindowChangeText,0,s); }
void frame(WindowResult& v,int item,int value) { change(v,item,WindowChangeFrame,value); }
void visible(WindowResult& v,int item,bool on) { change(v,item,on?WindowChangeSet:WindowChangeClear,6); }
void icon(WindowResult& v,int item,const char* file,int index)
{
    change(v,item,WindowChangeSprite,0,file);
    frame(v,item,index);
}
void box(WindowResult& v,const string& message,int kind=BoxPopup)
{
    v.box.kind=kind;
    label(v.box.text,message);
}

void townServices(const Book& b,const ScreenControls& e,ScreenControlsResult& r)
{
    if (e.screen!=10 || e.city.visiting<0 || e.room<3 || r.count>13) return;
    const auto& text=b.text.advanced_classes.workshop;
    auto button=[&](const char* key,const char* file,const string& name,const string& help,int w,int h) {
        auto& control=r.items[r.count++];
        label(control.name,key); label(control.sprite,file); label(control.caption,name);
        label(control.hint,help); label(control.help,help);
        control.width=w; control.height=h;
    };
    button("ac.smith","upgrsmth.def",text.smith(),text.smithHelp(),46,40);
    button("ac.enchanter","enchant.def",text.enchanter(),text.enchanterHelp(),46,40);
    button("ac.time","avxmktt0.def",text.timeMarket(),text.timeMarketHelp(),64,64);
}

struct WorkshopQuote {
    int shade,sign;
    bool available;
    string notice;
};
WorkshopQuote offer(const Book& b,const TownCommand& e,int id)
{
    const auto& text=b.text.advanced_classes.workshop;
    int rank=e.plan.levels[id], machine=id%12/3;
    if (rank==3) return {1,0,false,text.maximumLevel()};
    auto worn=e.leader.worn;
    if (!(machine==3?worn[4] && worn[5] && worn[6]:worn[4+machine]))
        return {2,1,false,machine==3?text.requireAll():text.missingMachine()};
    if (rank==2)
        for (int i=id/12*12;i<id/12*12+12;++i)
            if (e.plan.levels[i]==3) return {3,1,false,text.ultimateLimit()};
    const auto& grade=designs[id].grades[rank];
    if (!trained(e.leader.career.skills,grade)) return {2,1,false,text.missingSkills()};
    for (int i=0;i<7;++i)
        if (grade.price[i]>e.wallet.resources[i]) return {2,2,false,text.shortOfResources()};
    return {0,-1,true,text.purchaseUpgrade()};
}

void workshop(const Book& b,const TownCommand& e,TownCommandResult& r)
{
    if ((e.origin!=TownSourceMenu && e.origin!=TownSourceBuilding) || e.city.visiting<0 ||
        e.city.visiting!=e.leader.hero) return;
    const auto& text=b.text.advanced_classes.workshop;
    auto& v=r.view;
    int& master=v.values[0]; int& page=v.values[1]; int& chosen=v.values[2];
    int& swap=v.values[4]; int& seen=v.values[5];
    auto open=[&](int owner){
        r.action=TownResponsePanel; v.next=WindowKindWorkshop;
        master=owner; page=swap=0; chosen=seen=-1;
    };
    if (e.step==TownStepStart) {
        if (e.origin==TownSourceBuilding) {
            if (e.building==14) {r.action=TownResponseTimeMarket; return;}
            if (e.demolition && std::none_of(e.built+10,e.built+14,[](int n){return !!n;})) return;
            if (e.building==16) open(0);
            else if (e.building>=0 && e.building<=4) open(1);
        } else if (!strcmp(e.key,"ac.smith")) open(0);
        else if (!strcmp(e.key,"ac.enchanter")) open(1);
        else if (!strcmp(e.key,"ac.time")) r.action=TownResponseTimeMarket;
        return;
    }
    if (master<0 || master>1 || page<0 || page>3 || chosen<-1 || chosen>=24) return;
    if (e.step==TownStepClosed) {
        if (swap) open(1-master);
        else if (e.origin==TownSourceBuilding && e.demolition) {
            r.resumeDemolition=e.building==16 || (e.building>=0 && e.building<=4 && !e.built[26] &&
                std::none_of(e.built+30,e.built+37,[](int n){return !!n;}));
        }
        return;
    }
    int item=e.input.item, action=e.input.action;
    if (e.step==TownStepPurchased) {
        label(v.sound,master?"Enchant Item.wav":"fixit.wav");
    } else if (action==WindowActionOpen) {
        change(v,0,WindowChangePicture,0,master?"dl_wm_1.pcx":"dl_wm_0.pcx");
        frame(v,50,master);
        const auto smith=text.smith(), enchanter=text.enchanter();
        for (int i:{51,52}) writeText(v,i,master?enchanter:smith);
        constexpr const char* tabs[]={"Ballista","Ammo Cart","First Aid Tent"};
        for (int i=0;i<3;++i) writeText(v,23+i,tabs[i]);
        writeText(v,26,text.allMachines());
        writeText(v,27,master?smith:enchanter); writeText(v,28,"Exit");
        if (master) {
            for (int i:{1,2,3,41}) icon(v,i,"wm_ench.def",0);
            icon(v,103,"enchant.def",0); icon(v,104,"upgrsmth.def",0);
            for (int i:{30722,30723}) icon(v,i,"enchmage.def",0);
        }
    } else if (action==WindowActionPress || action==WindowActionRight) {
        if (item>=1 && item<=15) {
            int id=master*12+3*page+(item-1)%3;
            if (action==WindowActionPress) chosen=id;
            else { box(v,designs[id].effect); return; }
        } else {
            if (chosen>=0 && oneOf(item,{41,42,48})) box(v,designs[chosen].effect);
            else if (chosen>=0 && item>=45 && item<=47) {
                auto needs=designs[chosen].grades[std::min(2,e.plan.levels[chosen])].needs;
                if (int(needs.size())>item-45) box(v,curves[needs.begin()[item-45].id].effect);
            }
            return;
        }
    } else if (action==WindowActionRelease) {
        if (item>=100 && item<=103) page=item-100;
        else if (item==30722 || item==30723) {
            if (chosen<0) {box(v,text.chooseUpgrade(),BoxMessage); return;}
            int level=e.plan.levels[chosen];
            if (seen==level) {
                auto q=offer(b,e,chosen);
                if (!q.available) box(v,q.notice,BoxMessage);
                else {
                    r.upgrade={chosen,level,level+1};
                    for (int i=0;i<7;++i) r.payment.change[i]=-designs[chosen].grades[level].price[i];
                }
                return;
            }
        } else if (oneOf(item,{104,30720,30721})) {
            swap=item==104;
            v.close=WindowCloseAccept;
            return;
        } else return;
    } else return;
    for (int i=0;i<3;++i) {
        int id=12*master+page*3+i;
        auto q=offer(b,e,id);
        frame(v,1+i,page*3+i); writeText(v,4+i,designs[id].name);
        frame(v,7+i,q.shade); writeText(v,10+i,"Level "+to_string(e.plan.levels[id]));
        visible(v,13+i,q.sign>=0);
        if (q.sign>=0) frame(v,13+i,q.sign);
        writeText(v,60+i,e.leader.worn[4+i]?"1":"0");
    }
    for (int i=37;i<=49;++i) visible(v,i,chosen>=0);
    if (chosen<0) return;
    seen=e.plan.levels[chosen];
    auto q=offer(b,e,chosen);
    const auto& next=designs[chosen].grades[std::min(2,seen)];
    writeText(v,49,q.notice); frame(v,43,q.shade);
    frame(v,41,chosen%12); writeText(v,42,designs[chosen].name);
    writeText(v,48,"Level "+to_string(std::min(3,seen+1)));
    string skills,cost;
    int j=0;
    for (auto need:next.needs) {
        icon(v,45+j++,e.skillSheet,need.id*3+2+need.rank);
        skills+=string(rankName[need.rank])+" "+lessonName(b,need.id)+"\n";
    }
    while (j<3) visible(v,45+j++,false);
    constexpr const char* resources[]={"wood","mercury","ore","sulfur","crystal","gems","gold"};
    for (int i=0;i<7;++i) if (next.price[i])
        cost+=(cost.empty()?"":string(", "))+to_string(next.price[i])+" "+resources[i];
    writeText(v,40,skills); writeText(v,44,cost);
}

// Remember each hero's actual machines before combat. Retries and nested
// encounters have separate cells, including quick combat.
void deploy(const Book&,const BattleDeploy& e,BattleDeployResult& r)
{
    if (e.stage==5) {
        for (int side:{0,1}) {
            const auto& h=e.leaders[side]; auto out=side?r.right:r.left;
            int mask=0;
            if (h.id>=0 && h.plan.levels[10])
                for (int i=0;i<3;++i) if (h.worn[4+i]) mask|=1<<i;
            out[cell::machineHero]={1,h.id+1}; out[cell::equipment]={1,mask};
        }
        return;
    }
    if (e.stage!=4 || (!e.human[0] && !e.human[1])) return;
    for (int side:{0,1}) {
        const auto& h=e.leaders[side];
        if (h.id>=0 && h.plan.levels[0])
            for (int i=21*side;i<=21*side+10;++i)
                if (e.stacks[i].unit==146) r.stacks[i].morale=1;
    }
    bool reserved[187]={};
    auto blocked=[&](int hex){return e.blocked[hex] || reserved[hex];};
    auto join=[&](int side,int index,int hex,int extra=0) {
        if (!e.leaders[side].worn[4+index] || blocked(hex) || (extra && blocked(extra))) return;
        constexpr int machines[]={146,148,147};
        int unit=machines[index], front=hex+(side?-1:1);
        bool wide=e.wide[unit-146]!=0;
        if (wide && blocked(front)) return;
        for (int i=21*side;i<21*side+20;++i) if (e.vacant[i] && !r.stacks[i].unit) {
            auto& out=r.stacks[i];
            out.unit=unit; out.hex=hex; out.extra=extra;
            reserved[hex]=true;
            if (wide) reserved[front]=true;
            return;
        }
    };
    int grade=e.leaders[0].id>=0?e.leaders[0].plan.levels[11]:0;
    if (grade) { join(0,0,51,52); join(0,1,18); join(0,2,153); }
    if (grade==3 && e.surrounded) { join(0,0,119,120); join(0,1,168); join(0,2,32,33); }
    if (e.leaders[1].id>=0 && e.leaders[1].plan.levels[11]) {
        join(1,0,67,66); join(1,1,32); join(1,2,169);
    }
    if (grade>=2 && e.surrounded)
        for (int i=0;i<21;++i) {
            auto& out=r.stacks[i];
            if (machine(out.unit?out.unit:e.stacks[i].unit)) {
                out.health=400; out.attack=out.defense=10;
            }
        }
}

void treat(const Book& b,const BattleAction& e,OrderRecovery& r)
{
    const auto& a=e.army;
    const auto& t=e.target;
    if (e.battle.quick || e.previous.unit!=147 || !a.present || !a.leader.career.skills[27] ||
        a.capacity<=0 || t.count>t.initial || t.initial<=0 || t.health<=0 || (t.count==t.initial && !t.wound)) return;
    const auto& text=b.text.advanced_classes.workshop;
    int half=healing(a.leader,a.plan,a.commanded?&a.officer:nullptr)/2;
    int n=half+b.roll(0,half);
    int left=std::max(0,a.capacity-n);
    // Restore the wounded creature before the other casualties. Only the
    // overheal enchantment is allowed to raise the initial stack size.
    int64_t excess=int64_t(n)-t.wound;
    int raised=amount((excess+t.health-1)/t.health,t.initial-t.count);
    r.count=t.count+raised; r.initial=t.initial;
    r.wound=amount(int64_t(raised)*t.health-excess); r.healed=n; r.improve=-1;
    label(r.note,raised==1?text.restoredOne(n):text.restored(num::hp{n},num::troops{raised}));
    if (left && a.plan.levels[8]==3 && chance(b,50)) {
        constexpr int weights[]={0,0,1,1,2,3,4};
        constexpr const char* names[]={"attack","defense","health","damage","speed"};
        r.improve=weights[b.roll(0,6)];
        label(r.learned,text.treatmentBonus(names[r.improve]));
    }
    int over=a.plan.levels[19];
    if (over && left && t.count<t.initial && !a.marked && (t.unit<174 || t.unit>191) &&
        a.tier>=0 && a.tier<7) {
        constexpr int gains[][7]={{6,5,4,3,2,1,1},{10,7,6,5,3,2,2},{20,10,10,8,5,4,3}};
        constexpr int odds[]={80,75,70,65,63,58,35};
        int extra=std::min(INT_MAX-t.initial,gains[over-1][a.tier]);
        if (extra && chance(b,odds[a.tier]+gradeValue(over,0,10,25))) {
            r.count+=extra; r.initial+=extra;
            left=amount(left-int64_t(extra)*t.health-100);
            label(r.extra,extra==1?text.overhealOne():text.overheal(extra));
        }
    }
    r.capacity=left;
    if (!left) label(r.empty,text.suppliesSpent(a.name));
}

void machineOrder(const Book& b,const BattleAction& e,BattleActionResult& out)
{
    auto& r=out.change;
    const auto& a=e.actor;
    if (e.stage==4 && !e.battle.placement) {
        if (e.left[cell::firedVolley]) out.left[cell::firedVolley]={1,0};
        if (e.right[cell::firedVolley]) out.right[cell::firedVolley]={1,0};
    } else if (e.stage==15) {
        treat(b,e,out.recovery);
    } else if (a.side>=0) {
        auto old=a.side?e.right:e.left;
        auto edits=a.side?out.right:out.left;
        if (e.stage==9 && !e.battle.quick && a.unit==147 && (a.side?e.defender:e.attacker)>=0) {
            for (int i=0;i<21;++i) {
                const auto& ally=e.allies[i];
                r.wound[i]=ally.generation>0 && !ally.temporary && ally.count>0 && !ally.wound && ally.count!=ally.initial;
            }
        } else if (e.stage==13 && e.battle.controller>=0 && e.army.present) {
            auto v=e.army.plan.levels;
            bool tent=a.unit==147 && e.order==11;
            if (tent && e.target.count>0) {
                r.follow=e.army.leader.career.skills[27]>0;
                if (v[18]) for (int id:{42,45,50,52,54,59,60,61,62,70,71,72,73,74,75}) r.dispel[id]=1;
                if (v[18]>=2) r.attack=r.defense=v[18]==2?3:5;
                if (v[18]==3) {r.speed=1; r.health=2;}
            }
            if (e.human && e.order==7 && a.unit==146 && a.count==1 && chance(b,gradeValue(v[0],10,20,20))) r.morale=1;
            if (e.battle.placement) return;
            int flags=0;
            if (!e.spent[0] && e.battle.round<=0 && v[0]==3 && (a.unit==146 || tent)) flags|=1;
            if (!e.spent[1] && v[6]==3 && tent) flags|=2;
            if (flags || old[cell::orderActor]) {
                edits[cell::orderActor]={1,flags?a.generation:0};
                edits[cell::extraOrders]={1,flags};
            }
        } else if (e.stage==14 && old[cell::orderActor]) {
            edits[cell::orderActor]=edits[cell::extraOrders]={1,0};
            if (e.battle.placement || !a.count || a.generation!=old[cell::orderActor]) return;
            for (int i:{0,1}) r.again[i]=!e.spent[i] && (old[cell::extraOrders]&(1<<i));
            if (r.again[1]) label(r.note,b.text.advanced_classes.workshop.secondAction());
        }
    }
}
