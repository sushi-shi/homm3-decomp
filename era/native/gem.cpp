#include "book.h"

namespace Era::Native {
namespace {
using std::string;
using std::to_string;

// Order of the host's Screen enum in era_input.h.
enum Surface { MapView, CombatView, HeroView, MeetingView, TownView,
    RecruitView, HallView, KingdomView, OptionsView, GuildView, TownMenuView, CombatMargin };
enum Site { Market=7, Bank=16, Dwelling=17, Derelict=24, Utopia=25,
            Camp=78, Crypt=84, Shipwreck=85, University=104 };
enum Faction { Castle=0, Tower=2, Dungeon=5, Stronghold=6, Fortress=7 };
enum Spell { Earthquake=14, Fireball=21, Inferno=22, MeteorShower=23, DeathRipple=24, Curse=42, Sorrow=50 };

enum Preference {
    Upgrades=1, Research=2, ConfirmOrders=4, SkipSiege=8, Ally=16, Enemy=32,
    Stats=64, Components=128, MapLabels=256,
    DefaultPreferences=Upgrades|Research|SkipSiege|Ally|Enemy|Stats|Components|MapLabels
};

bool enabled(int options, Preference flag)
{
    return ((options<0 ? DefaultPreferences : options) & flag)!=0;
}

void imageButton(const ScreenControls& e, ScreenControlsResult& r, const char* name,
                 const char* image, const char* words, int x, int y, int w, int h, bool menu=false)
{
    if (r.count>=e.room || x+w>e.width || y+h>e.height) return;
    auto& item=r.items[r.count++];
    label(item.name,name);
    label(item.sprite,image);
    label(item.hint,words);
    label(item.help,words);
    item.x=x;
    item.y=y;
    item.width=w;
    item.height=h;
    item.needsTownMenu=menu;
    item.optional=1;
}

bool pressed(const ScreenCommand& e, const char* name)
{
    return e.role==TargetButton && !e.down && e.device==InputLeft && !std::strcmp(e.button,name);
}

void change(WindowResult& r, int op, int item, int value, const string& text={})
{
    auto& c=r.changes[r.count++];
    c.item=item;
    c.op=op;
    c.value=value;
    label(c.text,text);
}

int guildLimit(int faction)
{
    if (faction==Castle) return 4;
    if (faction==Stronghold || faction==Fortress) return 3;
    return 5;
}

void darkness(const Book& b, const TravelShroud& e, TravelShroudResult& r)
{
    for (int unit:e.units) {
        if (unit==creature::darknessDragon || (unit>=0 && unit==e.upgrade)) {
            r.radius=b.measure("mobile_darkness",Metric::Power,0,0,0,0,std::clamp(e.width,0,255));
            return;
        }
    }
}

void repairs(const Book& b, const Scenario& e, ScenarioResult& r)
{
    // Griffin Cliff uses the built-in campaign slot regardless of its translated filename.
    if (e.campaignId==0 && e.scenario==3) r.dwellingGoal={1,Dwelling,25};
    if (r.searchDistance<=4096) r.searchDistance=32000;
    auto& c=r.classic;
    c.equipment=c.oneNotice=c.ownerCheck=1;
    c.limit=e.generated ? b.measure("gem_fixes",Metric::Limit,0,0,0,0,74) : 0;
    c.clearDefense=c.shipCombat=c.overflow=1;
    c.speed=9;
    c.replay=3;
    c.cheats=1; // The host checks the scenario ban and network rules.
    c.commanderMelee=c.foreignTown=c.swapBounds=c.skipTactics=1;
    c.archRepairs=c.buildingHints=c.freeBlockedDoor=1;
    c.corruptQuantity=4095;
    c.minimumQuantity=1;
    if (!b.has("machine_stock")) c.warMachinePrice=b.measure("gem_fixes",Metric::Cost,0,0,0,0,100);
}

void auras(const Book& b, const Scenario&, ScenarioResult& r)
{
    enum { Morale, EnemyMorale, Luck, EnemyLuck };
    auto& c=r.classic;
    c.replaceOmens=1;
    const int normal=b.measure("creature_auras",Metric::Power,0,0,0,0,5);
    const int promoted=b.measure("creature_auras",Metric::Power,0,1,0,0,5);
    c.auras[0]={creature::supremeArchangel,Morale,promoted};
    c.auras[1]={creature::hellBaron,EnemyLuck,promoted};
    c.auras[2]={creature::bloodDragon,EnemyMorale,promoted};
    c.auras[3]={creature::dracolich,EnemyMorale,normal};
    c.auras[4]={creature::ghostBehemoth,Luck,promoted};
}

// Each ingredient occurs once in a recipe. The clicked slot has priority,
// followed by the other pieces in its inventory, then the opposite inventory.
void assembly(const Book&, const ArtifactWork& e, ArtifactWorkResult& r)
{
    constexpr int worn=19;
    if (unsigned(e.slot)>=83) return;
    r.packFirst=e.slot>=worn;
    if (e.split) {
        r.complete=r.selected[e.slot]=e.items[e.slot]==e.product;
        return;
    }
    int slots[171];
    std::fill_n(slots,171,-1);
    for (int i=0;i<83;++i) {
        int id=e.items[i];
        if (unsigned(id)>=171 || !e.parts[id]) continue;
        int& best=slots[id];
        if (best<0 || i==e.slot ||
            (best!=e.slot && (best>=worn)!=r.packFirst && (i>=worn)==r.packFirst))
            best=i;
    }
    for (int id=0;id<171;++id) {
        if (!e.parts[id]) continue;
        if (slots[id]<0) return;
        r.selected[slots[id]]=1;
    }
    r.complete=r.selected[e.slot];
}

void tactics(const Book& b, const TacticalSpell& e, TacticalSpellResult& r)
{
    if (!e.known || !e.valid || e.mana<e.price ||
        (e.spell!=Fireball && e.spell!=Inferno && e.spell!=MeteorShower)) return;
    const int chance=b.measure("tactical_berserk",Metric::Chance,0,e.fire);
    if (chance) r.berserk=b.roll(1,10000)<=chance;
}

void battles(const Book&, const BattlePrepare& e, BattlePrepareResult& r)
{
    if (e.stage==2 && !e.leftHuman && !e.rightHuman && !e.tutorial && !e.remote)
        r.route=1;
}

void keymaster(const Book&, const KeymasterHint& e, KeymasterHintResult& r)
{
    label(r.text,e.visited ? "(Keymaster's Tent visited)" : "(Keymaster's Tent not visited)");
}

void restoreGuild(const Book&, const GuildRestoration& e, GuildRestorationResult& r)
{
    if (e.generated) r.level=guildLimit(e.faction);
}

void walk(const Book&, const StackWalk& e, StackWalkResult& r)
{
    if (e.wide && e.start==e.goal) r.cancel=1;
}

void spellBar(const Book&, const ScreenControls& e, ScreenControlsResult& r)
{
    if (e.screen==CombatMargin && e.width>=60 && e.height>=600) r.spellBar=1;
}

void markedSpell(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen!=CombatMargin || e.role!=TargetMarkedSpell || !e.localSide || unsigned(e.slot)>=10) return;
    if (e.device==InputKeyboard && e.down && e.key==PressDigit && e.digit==(e.slot+1)%10 &&
        e.spell>=0 && !e.tactics && (!e.cast || e.unlimited))
        r.action=RequestCast;
    else if (e.device==InputRight && e.down && e.spell>=0) r.action=RequestInspect;
    else if (e.device==InputLeft && !e.down) r.action=e.ctrl ? RequestClear : RequestAssign;
}

void spellHint(const Book&, const ScreenHint& e, ScreenHintResult& r)
{
    if (e.kind==HintMarkedSpell && e.screen==CombatMargin && unsigned(e.slot)<10)
        label(r.message,"{"+to_string((e.slot+1)%10)+"} "+e.name);
}

bool guardedSite(int id)
{
    return id==Bank || id==Utopia || id==Shipwreck || id==Derelict || id==Crypt;
}

void seeGuards(const Book&, const AdventureEnter& e, AdventureEnterResult& r)
{
    // The defender list is visible before a fight, including one the
    // visiting hero does not survive. Refresh it afterwards on return.
    if (guardedSite(e.visit.object)) r.task=EntryTaskRemember;
}

void remember(const Book&, const AdventureEnd& e, AdventureEndResult& r)
{
    if (!e.arrived || !e.sameObject) return;
    if (e.visit.object==Market || e.visit.object==Camp || guardedSite(e.visit.object))
        r.task=VisitTaskRemember;
}

void siteHint(const Book&, const AdventureLook& e, AdventureLookResult& r)
{
    if (!e.seen || (e.phase!=LookPopup && e.phase!=LookHover)) return;
    if (e.object==Market) {
        if (e.popup) r.show=PreviewMarket;
        else {
            int stock=0;
            for (const auto& good:e.items)
                if (good.label[0]) ++stock;
            label(r.text,string(e.map ? "\n" : " ")+"Last seen with "+to_string(stock)+
                (stock==1 ? " artifact." : " artifacts."));
        }
    } else if (e.popup) {
        if (e.object==Camp && e.quantity>=0) r.show=PreviewCamp;
        else if (e.object==University && e.hero>=0) r.show=PreviewSchool;
        else if (e.available && guardedSite(e.object)) r.show=PreviewGuards;
    }
}

void market(const Book&, const Window& e, WindowResult& r)
{
    if (e.window!=WindowKindMarket || e.action!=WindowActionOpen) return;
    change(r,WindowChangeText,36,0,"Black Market");
    change(r,WindowChangeText,37,0,"Last seen on day "+to_string(e.values[28]));
    for (int i=0;i<7;++i) {
        const int widget=5*i+1;
        if (e.values[i]<0) {
            change(r,WindowChangeClear,widget,6);
            continue;
        }
        change(r,WindowChangeFrame,widget,e.values[i]);
        for (int j=0;j<3;++j)
            change(r,WindowChangeText,widget+2+j,0,to_string(e.values[(j+1)*7+i]));
    }
}

void artifactHint(const Book&, const ArtifactDetails& e, ArtifactDetailsResult& r)
{
    r.skills=enabled(e.options,Stats);
    r.list=enabled(e.options,Components);
}

void portraits(const Book&, const CombatPortrait& e, CombatPortraitResult& r)
{
    static constexpr const char* files[2][18]={
        {"CH00","CH01b","CH02","CH03b","CH04b","CH05","CH06","CH07b","CH08",
         "CH09b","CH010","CH011b","CH013","CH013b","CH014","CH015","CH16","CH17"},
        {"CH00b","CH01","CH02b","CH03","CH04","CH05b","CH06b","CH07","CH08b",
         "CH09","CH010b","CH11","CH012","CH012b","CH014","CH015","CH16b","CH17b"}
    };
    if (unsigned(e.profession)<18) label(r.sprite,string(files[e.female!=0][e.profession])+".def");
}

int vortexRate(const Book& b)
{
    return b.measure("manual_vortex",Metric::Power,100);
}

string vortexText(const Book& b)
{
    return "Once a week the town owner can fill a visiting or garrison hero's mana to "+
        to_string(vortexRate(b))+"% of its normal maximum.";
}

void vortexDescription(const Book& b, const Description& e, DescriptionResult& r)
{
    if (e.kind==8 && e.id==Dungeon && e.subject==21) label(r.text,vortexText(b));
}

void vortex(const Book& b, const ManaVortex& e, ManaVortexResult& r)
{
    if (e.popup) {
        label(r.text,vortexText(b)+(e.available ? "\n\nThe vortex is charged." : "\n\nUsed this week."));
        return;
    }
    r.action=1;
    if (!e.activate && e.human) return;
    if (!e.owned) label(r.text,"Only the town owner may use this vortex.");
    else if (!e.present) label(r.text,"A hero must be in town to use the vortex.");
    else if (!e.available) label(r.text,"The vortex has already been used this week.");
    else {
        const int target=int(std::clamp<int64_t>(int64_t(e.maximum)*vortexRate(b)/100,0,SHRT_MAX));
        if (e.mana>=target) label(r.text,string(e.name)+" cannot gain more mana here.");
        else {
            r.action=2;
            r.mana=target;
            if (e.activate)
                label(r.text,"Give "+string(e.name)+" "+to_string(target-e.mana)+
                    " spell points and use this week's charge?");
        }
    }
}

void portals(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen==MapView && e.role==TargetMap && e.ctrl && e.device==InputRight && e.down) {
        r.action=RequestPanel;
        r.panel=OpenPortals;
    }
}

void orderButtons(const Book&, const ScreenControls& e, ScreenControlsResult& r)
{
    if (e.screen!=CombatView) return;
    imageButton(e,r,"wait_all","b_allwait.def","Wait with all eligible troops (Alt+W)",735,6,12,12);
    imageButton(e,r,"defend_all","b_allwait.def","Defend with all eligible troops (Alt+D)",782,6,12,12);
}

void issueOrders(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen!=CombatView || !e.localSide) return;
    const bool key=e.device==InputKeyboard && e.down && e.alt;
    if (pressed(e,"wait_all") || (key && e.key==PressW)) r.order=OrderAllWait;
    if (pressed(e,"defend_all") || (key && (e.key==PressD || e.key==PressSpace))) r.order=OrderAllDefend;
    if (r.order) r.action=RequestOrder;
}

void groupOrder(const Book&, const GroupOrder& e, GroupOrderResult& r)
{
    const bool wait=e.command==0;
    // A changed controller ends the queue. An already waiting troop or
    // exempt siege engine takes its own turn without inheriting the order.
    if (e.opposing || !e.human || !e.controlled || (wait && e.phase)) return;
    if (e.unit==creature::arrowTowers || (wait && e.waited) ||
        (e.siege && enabled(e.options,SkipSiege))) {
        r.order=e.begin ? 0 : 1;
        return;
    }
    r.order=2;
    if (e.begin && (e.versus || enabled(e.options,ConfirmOrders)))
        label(r.question,wait ? "Wait with all remaining eligible troops?" : "Defend with all remaining eligible troops?");
}

void trainingButton(const Book&, const ScreenControls& e, ScreenControlsResult& r)
{
    if (e.screen==TownView && enabled(e.enhancements,Upgrades))
        imageButton(e,r,"upgrade_armies","t_upgrall.def","Upgrade all affordable troops in town",304,452,60,30);
}

string price(const int* costs, const int* funds=nullptr)
{
    static const char* names[]={"wood","mercury","ore","sulfur","crystal","gems","gold"};
    string line;
    for (int i=6;i>=0;--i) {
        if (costs[i]<=0) continue;
        if (!line.empty()) line+=", ";
        line+=to_string(costs[i])+" "+names[i];
        if (funds && funds[i]<costs[i])
            line+=" ("+to_string(int64_t(costs[i])-funds[i])+" short)";
    }
    return line.empty() ? "free" : line;
}

void training(const Book& b, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen!=TownView || e.device!=InputLeft || e.upgrades.wallet.player<0 ||
        !enabled(e.enhancements,Upgrades)) return;
    const bool all=pressed(e,"upgrade_armies");
    int first=0, end=14;
    if (!all) {
        if (!e.down || !e.heldA) return;
        switch (e.role) {
        case TargetGarrison: end=7; break;
        case TargetVisitor: first=7; break;
        case TargetGarrisonSlot: case TargetVisitorSlot:
            if (unsigned(e.slot)>=7) return;
            first=e.slot+(e.role==TargetVisitorSlot ? 7 : 0);
            end=first+1;
            break;
        default: return;
        }
    }
    string list;
    int total[7]={};
    bool any=false;
    for (int i=first;i<end;++i) {
        const auto& offer=e.upgrades.units[i];
        if (offer.count<=0 || offer.target<0) continue;
        // A mass upgrade never retrains a promoted dragon or spends
        // the skeletons a player might be keeping for necromancy.
        if (end-first>1 && (offer.source==creature::skeleton ||
            (offer.source==creature::diamondDragon && offer.target==creature::faerieDragon))) continue;
        bool enough=true;
        for (int j=0;j<7;++j)
            if (int64_t(total[j])+offer.price[j]>e.upgrades.wallet.resources[j]) enough=false;
        if (!enough) continue;
        for (int j=0;j<7;++j) total[j]+=offer.price[j];
        r.selected[i]=1;
        any=true;
        if (all) list+=string(i<7 ? "\nGarrison " : "\nVisitor ")+to_string(i%7+1)+"   "+
            to_string(offer.count)+" "+b.name(offer.count==1 ? thingUnit : thingUnits,offer.target);
    }
    if (any) {
        r.action=RequestUpgrade;
        if (all) {
            r.prompt.kind=PromptQuestion;
            label(r.prompt.text,"Train the following stacks for "+price(total)+"?\n"+list);
        }
    } else if (all) {
        r.action=RequestNotice;
        label(r.notice,"No troop upgrade is available within the town's budget.");
    }
}

void trainingHint(const Book&, const ScreenHint& e, ScreenHintResult& r)
{
    if (e.kind==HintUpgrade && enabled(e.enhancements,Upgrades))
        label(r.message,to_string(e.offer.count)+" "+e.before+" -> "+e.after+"   "+price(e.offer.price,e.wallet.resources));
}

void shortcuts(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (!e.down) return;
    if (e.screen==MapView) {
        if (e.device==InputKeyboard && e.ctrl && e.key==PressL) r.action=RequestLoad;
        else if (e.role==TargetMap && !e.ctrl && e.device==InputRight && e.alt && e.hero>=0) {
            if (e.mapHero==e.hero) r.action=RequestInspect;
            else {
                r.action=RequestNavigate;
                r.move=NavigateRoute;
            }
        } else if (e.role==TargetMap && e.device==InputLeft && e.shift && !e.ctrl &&
                   e.mapHero>=0 && e.mapHero!=e.hero) {
            if (!e.alt) {
                r.action=RequestNavigate;
                r.move=NavigateSelectHero;
            } else if (!e.step) {
                r.action=RequestPrompt;
                r.prompt.kind=PromptQuestion;
                label(r.prompt.text,"Dismiss "+string(e.mapName)+"?");
            } else if (e.reply==1) {
                r.action=RequestNavigate;
                r.move=NavigateDismissHero;
            } else r.action=RequestConsume;
        }
    } else if (e.device==InputRight && e.screen==HeroView) {
        if (e.leftCtrl && e.role==TargetArmy) r.action=RequestBanner;
        else if (e.role==TargetBackpackView || e.role==TargetQuestLog) {
            r.action=RequestNotice;
            r.popup=1;
            label(r.notice,e.role==TargetQuestLog ? "Open the quest log." : "Open the backpack.");
        }
    } else if (e.device==InputRight && e.screen==CombatView) {
        if (e.role==TargetGeneral && enabled(e.enhancements,e.friendly ? Ally : Enemy)) r.action=RequestInspect;
        else if (e.role==TargetSurrender && e.localSide) r.action=RequestSurrender;
    }
}

void estimates(const Book&, const ScreenHint& e, ScreenHintResult& r)
{
    string text;
    if (e.kind==HintRoute) {
        text=e.name;
        if (e.cost<=0) text+=" cannot reach this destination.";
        else {
            text+=" needs "+to_string(e.cost)+" movement points. ";
            if (e.cost>e.available) text+="The journey takes more than one turn.";
            else text+=to_string(e.available-e.cost)+" remaining.";
        }
    } else if (e.kind==HintSurrender) {
        text="You have "+to_string(e.available)+" gold.";
        if (e.cost>=0) text+="\nSurrender costs "+to_string(e.cost)+" gold.";
    } else if (e.kind==HintDate) {
        char time[32];
        std::snprintf(time,sizeof(time),"%02d:%02d:%02d",e.hour,e.minute,e.second);
        text=string("Local time ")+time;
        if (e.battery>=0) text+="\nBattery "+to_string(e.battery)+"%";
    } else return;
    label(r.message,text);
}

void curses(const Book& b, const CreatureRanks& e, CreatureRanksResult& r)
{
    if (e.basic) return;
    const bool cyclops=e.unit==creature::cyclops || e.unit==creature::cyclopsKing;
    const bool sorrow=e.unit==creature::lich || e.unit==creature::powerLich || e.unit==creature::nightmare;
    const bool after=e.unit==creature::hellSteed;
    if (!cyclops && !sorrow && !after && e.unit!=creature::magog) return;
    for (auto& row:r.rows) {
        if ((row.kind!='a' && row.kind!='p') ||
            (row.detail!=DeathRipple && row.detail!=Fireball && row.detail!=Earthquake)) continue;
        if (cyclops) {
            row.kind='f';
            row.detail='E';
            const int unlock=b.measure("veteran_curses",Metric::Limit,0,0,0,0,11);
            for (int rank=0;rank<=10;++rank) row.level[rank]=rank>=unlock;
        } else if ((row.kind=='a')==after) {
            row.kind=after ? 'K' : 'J';
            row.detail=sorrow ? Sorrow : Curse;
            // Rank records and their combat rolls use whole percentages.
            for (int rank=0;rank<=10;++rank)
                row.level[rank]=b.measure("veteran_curses",Metric::Chance,0,rank)/100;
        }
    }
}

void mix(const Book& b, const FestivalMix& e, FestivalMixResult& r)
{
    if (e.mode==0) {
        for (int slot=0;slot<14;++slot) {
            int towns[]={0,1,2,3,4,5,6,7,8};
            for (int i=8;i>0;--i) std::swap(towns[i],towns[b.roll(0,i)]);
            for (int t=0;t<9;++t) r.sources[t*14+slot]=towns[t];
        }
    } else std::copy_n(e.sources,126,r.sources);
    r.undeadDragons=r.reverseDiscount=1;
    r.disarm=creature::grandElf;
    r.slow=creature::skeleton;
    r.speed=b.measure("april_chaos",Metric::Power,0,0,0,0,99);
}

void prank(const Book& b, const FestivalAction& e, FestivalActionResult& r)
{
    if (e.kind==0 && e.targets<=0) return;
    const int chance=b.measure("april_chaos",Metric::Chance,0,e.kind);
    if (!chance || b.roll(1,10000)>chance) return;
    if (e.kind==0) r.index=b.roll(0,e.targets-1);
    else r.prank=1;
}

void preferences(const Book&, const EnhancementStore& e, EnhancementStoreResult& r)
{
    r.defaults=e.stored<0 ? DefaultPreferences : e.stored;
    r.options=r.defaults;
    if (e.research>=0)
        r.options=(r.defaults&~Research) | (e.research ? Research : 0);
}

void optionsButton(const Book&, const ScreenControls& e, ScreenControlsResult& r)
{
    if (e.screen!=OptionsView || !e.room) return;
    auto& button=r.items[r.count++];
    label(button.name,"preferences");
    label(button.caption,"Game enhancements");
    label(button.help,"Change shortcuts and hints. Guild research choices take effect on the next map.");
}

void optionsCommand(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen==OptionsView && pressed(e,"preferences")) {
        r.action=RequestPanel;
        r.panel=OpenEnhancements;
    }
}

void optionsWindow(const Book& b, const Window& e, WindowResult& r)
{
    if (e.window!=WindowKindEnhancements) return;
    static constexpr struct { const char* feature; const char* name; const char* help; } options[]={
        {"town_training","Town upgrades","Hold A to check prices and train a stack or an entire army. The town button trains both armies."},
        {"spell_research","Spell research (next map)","Set up research decks when a map starts. Changing this preference leaves the current map unchanged."},
        {"group_orders","Confirm group orders","Ask before issuing a group order. Battles between two human players always ask."},
        {"group_orders","Skip siege weapons","Skip war machines during group orders."},
        {"quick_commands","Inspect friendly hero","Right-click your general in combat to inspect the hero."},
        {"quick_commands","Inspect opposing hero","Right-click the opposing general in combat to inspect the hero."},
        {"known_sites","Artifact bonuses","Include primary skill bonuses in artifact descriptions."},
        {"known_sites","Combination recipes","List the parts of a combination artifact and show which ones the hero owns."},
        {nullptr,"Map labels","Hold Alt on the adventure map to see names of explored objects."}
    };
    const auto active=[&](int i) { return !options[i].feature || b.has(options[i].feature); };
    const auto help=[&](int i) {
        string line=options[i].help;
        if (!active(i)) line+=" This feature is not installed for this map.";
        else if (i==1) line+=e.values[9] ? " Research is active here." : " Research is off here.";
        return line;
    };
    if (e.action==WindowActionOpen) {
        change(r,WindowChangePlayer,30000,e.player);
        change(r,WindowChangeHotkey,30722,1);
        change(r,WindowChangeText,0,0,"Game enhancements");
        for (int i=0;i<9;++i) {
            change(r,WindowChangeFrame,i+1,active(i) && e.values[i]);
            change(r,WindowChangeHint,i+1,0,help(i));
            change(r,WindowChangeText,i+11,0,options[i].name);
            change(r,WindowChangeHint,i+11,0,help(i));
            if (!active(i)) change(r,WindowChangeEnable,i+1,0);
        }
        change(r,WindowChangeClear,10,6);
        change(r,WindowChangeClear,20,6);
    } else if (e.action==WindowActionRelease && e.item==30722) r.close=WindowCloseAccept;
    else if (e.action==WindowActionPress || e.action==WindowActionRight) {
        const int i=e.item>10 ? e.item-11 : e.item-1;
        if (unsigned(i)>=9) return;
        if (e.action==WindowActionRight) {
            r.box.kind=BoxPopup;
            label(r.box.text,help(i));
        } else if (active(i)) {
            label(r.sound,"Button.wav");
            r.values[i]=!e.values[i];
            change(r,WindowChangeFrame,i+1,r.values[i]);
        }
    }
}

void guildLabels(const GuildQuote& e, GuildLabels& r)
{
    r.enabled=enabled(e.options,Research);
    r.maximum=guildLimit(e.faction);
    const string instructions="{Mage Guild research}\n\nClick a scroll to look for alternatives of the same level. "
        "Each town may pay for one draw per day. Closing a paid draw leaves the first spell pending. "
        "Research one scroll at a time. "
        "An unfinished spell cannot be learned. You can finish it for free or pay to draw again on a later day. "
        "The chosen spell then becomes permanent.";
    label(r.greeting,instructions+"\n\nRight-click a scroll for details.");
    label(r.help,instructions+"\n\nView this guild's remaining spells?");
    label(r.head,"Remaining spells");
    label(r.leave,"Leave the Mage Guild");
    for (int level=1;level<=5;++level)
        label(r.levels[level-1].title,"Level "+to_string(level));
}

struct ResearchDraw {
    std::array<int,7> cost{};
    int offers=0;
};

// The display, the fresh quote before payment and the actual exchange
// all see the same terms. Looking at the price never advances the deck.
ResearchDraw researchDraw(const Book& b, const GuildShelf& e)
{
    ResearchDraw draw;
    if (e.permanent || e.level<1 || e.level>5) return draw;
    for (int id:{resource::gold,resource::mercury,resource::sulfur,resource::crystal,resource::gems})
        draw.cost[id]=b.measure("spell_research",Metric::Cost,0,0,e.level,0,1000000,priceOf(id));
    if (!e.owned || !e.turn || !e.deck.count || e.spent || (e.active>=0 && e.active!=e.slot))
        return draw;
    for (int i=0;i<7;++i)
        if (draw.cost[i]>e.wallet[i]) return draw;
    draw.offers=b.measure("spell_research",Metric::Limit,e.deck.count,0,e.level,1,std::min(e.deck.count,2));
    return draw;
}

void quoteShelf(const Book& b, const GuildShelf& e, GuildTerms& r)
{
    const string name=e.name;
    if (e.permanent) {
        label(r.hint,name+" is permanent.");
        label(r.popup,"{"+name+"} cannot be replaced.\n");
        return;
    }
    const bool open=e.active==e.slot;
    r.open=open;
    const auto draw=researchDraw(b,e);
    std::copy(draw.cost.begin(),draw.cost.end(),r.price);
    r.offers=draw.offers;
    const char* status=!e.turn || !e.owned ? "Only the town owner can research here." :
        e.active>=0 && !open ? "Finish the other spell first." :
        !e.deck.count ? "No other spell remains at this level." :
        e.spent ? "This town already paid for research today." :
        !r.offers ? "Insufficient resources." : "Ready for research.";
    label(r.hint,name+" - "+(open ? "Under research. Finish for free." : status));
    label(r.popup,open ? "Under research. Finish to make this spell available.\n\n" :
        "{"+name+"} may be replaced.\n");
    label(r.title,open ? "Heroes cannot learn this spell yet." : "Heroes can learn this spell.");
    label(r.about,open ? "Finish for free or pay to draw again." : "Pay to draw a replacement. Closing a draw keeps the first spell pending.");
    label(r.notice,status);
    label(r.pay,open ? "Pay to continue" : "Pay to begin");
    label(r.finish,"Finish research for free");
    label(r.cancel,"Cancel");
    label(r.head,r.offers==2 ? "Choose one spell" : "One spell available");
    label(r.accept,"Keep permanently and teach this spell");
    label(r.decline,"Keep under research");
}

void guildQuote(const Book& b, const GuildQuote& e, GuildQuoteResult& r)
{
    if (e.view==GuildViewHall) guildLabels(e,r.labels);
    else if (e.view==GuildViewShelf) quoteShelf(b,e.shelf,r.terms);
    else if (e.view==GuildViewBook && !e.hasBook && e.hero>=0) {
        // Birth of a Barbarian assigns Yog to Solmyr's hero slot.
        if (e.campaignId==14 && e.hero==45) {
            r.sale=1;
            return;
        }
        r.bookPrice=e.cost;
        r.sale=e.gold<e.cost ? 2 : 3;
        label(r.message,(e.gold<e.cost ? "A spellbook costs " : "Buy a spellbook for ")+
              to_string(e.cost)+(e.gold<e.cost ? " gold. You have too little gold." : " gold?"));
    }
}

void guildPool(const Book& b, const GuildAction& e, GuildActionResult& r)
{
    if (e.level<1 || e.level>5) return;
    r.commit=1;
    const int normal=6-e.level;
    auto& deck=r.deck;
    if (e.stage==1) {
        // The Library exposes one reserved scroll. The other cards retain
        // their exact order, including any previously declined candidates.
        for (int i=0;i<e.prior.count;++i)
            if (e.prior.cards[i]!=e.current[normal]) deck.cards[deck.count++]=e.prior.cards[i];
        return;
    }
    bool used[70]={};
    for (int i=0;i<6;++i) {
        const int id=e.current[i];
        if (id<0) continue;
        r.locked[i]=e.required[i];
        if (i<normal+e.library || r.locked[i]) used[id]=true;
    }
    if (e.level>guildLimit(e.faction)) return;
    // The Tower's unbuilt Library shares the first draw. A compulsory
    // reserve is never put into circulation.
    if (e.faction==Tower && !e.library) {
        const int id=e.current[normal];
        if (id>=0 && !used[id] && e.eligible[id]) {
            deck.cards[deck.count++]=id;
            used[id]=true;
        }
    }
    const int fixed=deck.count;
    for (int id=0;id<70;++id)
        if (e.eligible[id] && !used[id]) deck.cards[deck.count++]=id;
    for (int i=deck.count-1;i>fixed;--i) std::swap(deck.cards[i],deck.cards[b.roll(fixed,i)]);
}

void guildAction(const Book& b, const GuildAction& e, GuildActionResult& r)
{
    if (e.stage!=2) {
        guildPool(b,e,r);
        return;
    }
    const auto& shelf=e.shelf;
    if (!shelf.owned || !shelf.turn || shelf.permanent) return;
    if (e.choose==-1) {
        if (e.finish && shelf.active==shelf.slot) {
            r.commit=r.permanent=1;
            r.spell=shelf.spell;
        }
        return;
    }
    if (e.offers!=researchDraw(b,shelf).offers || unsigned(e.choose)>=unsigned(e.offers)) return;
    r.commit=1;
    r.permanent=e.finish;
    r.spell=shelf.deck.cards[e.choose];
    // Exchange the chosen card with the old spell and put the declined
    // alternative behind it. The finite deck never rerolls on a quote.
    for (int i=e.offers;i<shelf.deck.count;++i) r.deck.cards[r.deck.count++]=shelf.deck.cards[i];
    r.deck.cards[r.deck.count++]=shelf.spell;
    if (e.offers==2) r.deck.cards[r.deck.count++]=shelf.deck.cards[1-e.choose];
}

void guildCommand(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen!=GuildView || e.role!=TargetGuildSpell || !e.down) return;
    if (e.device==InputRight || (e.device==InputLeft && e.covered)) r.action=RequestInspect;
    else if (e.device==InputLeft) r.action=RequestResearch;
}

void menuButton(const Book&, const ScreenControls& e, ScreenControlsResult& r)
{
    if (e.screen==TownView)
        imageButton(e,r,"town_services","t_option.def","Open town services (~)",163,387,64,22,true);
}

void menuCommand(const Book&, const ScreenCommand& e, ScreenCommandResult& r)
{
    if (e.screen!=TownView) return;
    if (pressed(e,"town_services") || (e.device==InputKeyboard && e.down && e.key==PressTilde)) {
        r.action=RequestPanel;
        r.panel=OpenTownMenu;
    }
}
}

void gem(Book& b)
{
    b.system("mobile_darkness",darkness);
    b.metrics("mobile_darkness",{Metric::Power});
    b.system("gem_fixes",repairs,assembly,keymaster,restoreGuild,walk);
    b.metrics("gem_fixes",{Metric::Cost,Metric::Limit});
    b.system("creature_auras",auras);
    b.metrics("creature_auras",{Metric::Power});
    b.system("computer_battles",battles);
    b.system("tactical_berserk",tactics);
    b.metrics("tactical_berserk",{Metric::Chance});
    b.system("spell_bar",spellBar,markedSpell,spellHint);
    b.system("known_sites",seeGuards,remember,siteHint,market,artifactHint);
    b.system("manual_vortex",vortex,vortexDescription);
    b.metrics("manual_vortex",{Metric::Power});
    b.system("hero_appearances",portraits);
    b.system("portal_routes",portals);
    b.system("group_orders",orderButtons,issueOrders,groupOrder);
    b.system("town_training",trainingButton,training,trainingHint);
    b.system("quick_commands",shortcuts,estimates);
    b.system("veteran_curses",curses);
    b.metrics("veteran_curses",{Metric::Limit,Metric::Chance});
    b.system("april_chaos",mix,prank);
    b.metrics("april_chaos",{Metric::Power,Metric::Chance});
    b.system("gem_settings",preferences,optionsButton,optionsCommand,optionsWindow);
    b.configure("gem_settings",DefaultPreferences);
    b.system("spell_research",guildQuote,guildAction,guildCommand);
    b.metrics("spell_research",{Metric::Cost,Metric::Limit});
    b.system("town_services",menuButton,menuCommand);

    b.priority("portal_routes",onScreenCommand,400);
    b.priority("quick_commands",onScreenCommand,200);
    b.priority("town_training",onScreenCommand,200);
    b.priority("spell_research",onScreenCommand,40);
    b.priority("known_sites",onAdventureEnter,-500);
    b.priority("known_sites",onAdventureEnd,-500);
    b.priority("computer_battles",onBattlePrepare,460);
    b.priority("veteran_curses",onCreatureRanks,-50);
}
}
