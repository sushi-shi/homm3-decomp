#include "book.h"
#include "../ai_profile.h"
#include <climits>
#include <iterator>

namespace Era::Native {
namespace {
// The game passes its spell, hero and level codes through private records.
enum Spell { Fly=6, DimensionDoor=8, TownPortal=9, ChainLightning=19,
             MeteorShower=23, Cure=37, Curse=42, StoneSkin=46, Haste=53, Slow=54 };
enum LevelPhase { Lessons=1, Award=2, Learned=3 };
enum LevelAction { Grant=3, Travel=10, Retrain=11 };
enum Specialty { Secondary, CreatureType, Resource, Magic, Universal, Speed, Other=8 };

int bounded(int64_t n)
{
    return int(std::clamp<int64_t>(n,0,INT_MAX));
}

bool computer(const Turn& e)
{
    return unsigned(e.player)<8 && e.wallet.player==e.player &&
           e.players[e.player].alive && !e.players[e.player].human;
}

int specialty(const Book& game,int kind,int subject)
{
    switch (kind) {
    case Secondary:
        switch (subject) {
        case skill::navigation: case skill::mysticism: case skill::eagleEye:
        case skill::estates: case skill::artillery: case skill::intelligence: return 30;
        case skill::logistics: case skill::armorer: case skill::offence:
        case skill::resistance: case skill::necromancy: return 120;
        }
        break;
    case CreatureType: case Universal:
        switch (subject) {
        case creature::ballista: case creature::troglodyte: case creature::imp: case creature::gnoll:
        case creature::dwarf: case creature::walkingDead: case creature::goblin:
            return kind==CreatureType ? 35 : 65;
        case creature::demon: case creature::skeleton: return kind==CreatureType ? 120 : 150;
        }
        if (kind==Universal && game.has("specialization")) return 115;
        break;
    case Resource: return 25;
    case Magic:
        if (!game.has("remagic") && (subject==ChainLightning || subject==Haste ||
                                     subject==MeteorShower || subject==StoneSkin)) return 35;
        return 65;
    case Speed: if (subject==2) return 150; break;
    case Other: if (subject==1) return 35; break;
    }
    return 100;
}

// Retain fractional weights until the final comparison. Active heroes and
// tavern candidates use the same natural stats, without equipment bonuses.
int score(const Book& game,const TurnCandidate& h)
{
    const int* p=h.primary;
    return bounded(int64_t(h.level)*6*specialty(game,h.ability,h.subject)+
                   (p[0]+p[1])*150+p[2]*100+p[3]*100-std::max(0,p[3]-18)*50);
}

void ranking(const Book& game,const Turn& e,TurnResult& r)
{
    if (e.phase==TurnPhaseStarting && e.first && e.day==1 && e.generated && game.has("strategy")) {
        r.walk=WalkActors;
        r.actors.scope=TurnScopeComputers;
        r.actors.count=1;
        return;
    }
    if (e.phase!=TurnPhaseBegin || !computer(e)) return;
    if (e.subject==TurnSubjectSummary) {
        if (e.players[e.player].tyrant) r.ranking.write=1;
        else r.walk=WalkRanking;
    } else if (e.subject==TurnSubjectRanking) {
        auto& next=r.ranking;
        next.write=1;
        next.count=e.candidates.count;
        for (int i=0;i<next.count;++i)
            next.heroes[i]={i,score(game,e.candidates.heroes[i])};
        std::sort(next.heroes,next.heroes+next.count,[&](const TurnRank& a,const TurnRank& b) {
            if (a.value!=b.value) return a.value>b.value;
            return e.candidates.heroes[a.slot].id<e.candidates.heroes[b.slot].id;
        });
    }
}

void founder(const Book& game,const TurnActor& e,TurnActorResult& r)
{
    const TurnFounders& f=e.founders;
    if (!f.active || f.tyrant || specialty(game,f.current.ability,f.current.subject)>=100) return;
    int best=99;
    for (int i=0;i<f.count;++i) {
        const auto& c=f.choices[i];
        const int value=specialty(game,c.ability,c.subject);
        if (value>best) {
            best=value;
            r.action=ActorActionReplace;
            r.successor=i;
        }
    }
}

void plan(const Book& game,const AIPlan&,AIPlanResult& r)
{
    r.equipment=game.has("rival_loadouts");
    r.troops=game.has("supply_lines") || game.has("sponsored_upgrades");
    r.upgrades=r.troops;
    r.reserve=2;
    r.mana=game.has("evening_refill") ? 1 : game.has("rival_handicaps") ? 2 : 0;
}

void consolidate(const Book& game,const AILink& e,AILinkResult& r)
{
    if (e.unit==e.target) {
        r.join=1;
    } else if (e.target>=0 && e.upgrades && (e.target==e.base || e.target==e.upgrade)) {
        r.join=1;
        r.improve=e.target==e.base;
        r.pay=!game.has("sponsored_upgrades");
    }
}

void draft(const Book&,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseBegin || e.subject!=TurnSubjectSummary || !computer(e) ||
        e.day<=1 || e.memory[0]==e.day || !e.mapOpen || e.players[e.player].tyrant) return;
    r.walk=WalkTavern;
}

void recruit(const Book& game,const TavernOrder& e,TavernOrderResult& r)
{
    if (e.stage==TavernStageGate) {
        r.visit=e.owner==e.player && e.visitor<0 && e.tavern;
        return;
    }
    if (e.stage!=TavernStageOffers || e.town<0 || e.limit<=0) return;
    int choice=-1, value=-1;
    for (int i=0;i<2;++i) {
        if (e.offers[i].id<0) continue;
        const int points=score(game,e.offers[i]);
        if (points>value) {
            value=points;
            choice=i;
        }
    }
    if (choice<0) return;
    if (e.mobile>=std::min(e.capacity,e.limit) || e.count>=20) {
        // A garrison captain cannot free a field slot. A named scenario
        // character must not be retired to make way for a better recruit.
        if (!e.generated) return;
        int last=e.count-1;
        while (last>=0 && !e.ranked[last].mobile) --last;
        if (last<0 || value<=e.ranked[last].value) return;
        r.drop=last;
        r.release=1;
    }
    r.hire=1;
    r.slot=choice;
    r.value=value;
    while (r.insert<e.count && value<=e.ranked[r.insert].value) ++r.insert;
}

bool worn(const AIItem& e,int id)
{
    return std::find(std::begin(e.worn),std::end(e.worn),id)!=std::end(e.worn);
}

// Swap marks equipment with another use later in the day. An unequipped
// duplicate never outranks the copy already serving the same purpose.
int appraise(const Book& game,const AIItem& e,int& swap)
{
    using namespace item;
    const int id=e.id, price=std::max(0,e.cost);
    const int* s=e.skills;
    const bool rest=e.night && !e.battle;
    if (e.equipped>1) return 0;
    if (e.combination>=0 || id==armageddonsBlade) return bounded(int64_t(price)*5);
    if (id>=everflowingCrystalCloak && id<=endlessPurseOfGold) {
        swap=1;
        return rest && !game.has("backpack") ? price/5 : 0;
    }
    if (id>=legsOfLegion && id<=headOfLegion) {
        swap=1;
        return rest && e.day%7==0 ? price/15 : 0;
    }
    if (id>=charmOfMana && id<=mysticOrbOfMana) {
        swap=1;
        return rest && e.refill!=1 && e.mana<e.maximum ? bounded(int64_t(price)*3) : 0;
    }
    if (id>=amuletOfTheUndertaker && id<=deadMansBoots) return s[skill::necromancy] ? price : 0;
    if (id>=garnitureOfInterference && id<=bootsOfPolarity)
        return s[skill::resistance] ? bounded(int64_t(price)*2) : price/2;
    if (id>=bowOfElvenCherrywood && id<=angelFeatherArrows)
        return s[skill::archery] ? bounded(int64_t(price)*2) : 0;
    if (id>=birdOfPerception && id<=emblemOfCognizance) return s[skill::eagleEye] ? price : 0;
    if (id>=statesmansMedal && id<=ambassadorsSash)
        return game.has("artifact_boost") || s[skill::diplomacy] ? price : 0;
    switch (id) {
    case spellScroll:
        if (e.knows) return 0;
        if (e.mod==Fly || e.mod==DimensionDoor || e.mod==TownPortal) {
            if (worn(e,e.mod==TownPortal ? tomeOfEarthMagic : tomeOfAirMagic)) return 0;
            swap=1;
            return e.night || e.battle ? 0 : 15000;
        }
        return price;
    case tomeOfFireMagic: case tomeOfWaterMagic: return 5000;
    case orbOfInhibition: case recantersCloak:
        return worn(e,armageddonsBlade) || s[skill::resistance] || s[skill::sorcery] ? 0 : price;
    case orbOfVulnerability: return worn(e,armorOfTheDamned) && worn(e,orbOfInhibition) ? price : 0;
    case orbOfDrivingRain: return e.hero==11 ? price : 2000;
    case orbOfTempestuousFire:
        if (e.armageddon) return bounded(int64_t(price)*5);
        return game.has("remagic") ? price : 2000;
    case sphereOfPermanence: return 25000;
    case badgeOfCourage: return worn(e,orbOfInhibition) ? price : 26000;
    case vialOfDragonBlood: swap=1; return e.dragons ? price : 0;
    case spiritOfOppression: return s[skill::leadership] ? 0 : price;
    case pendantOfCourage: return price/std::max(1,s[skill::leadership]);
    case pendantOfDispassion: return worn(e,orbOfInhibition) || worn(e,badgeOfCourage) ? price : 20000;
    case necklaceOfSwiftness: return 11000;
    case ringOfTheWayfarer: return 5500;
    case necklaceOfOceanGuidance: case bootsOfLevitation: case seaCaptainsHat:
        swap=1;
        return s[skill::navigation] && !e.battle && !game.has("backpack") ? price : 0;
    case equestriansGloves: case bootsOfSpeed:
        swap=1;
        return rest && !game.has("backpack") ? 90000 : 0;
    case angelWings: swap=1; return e.night || e.battle ? 0 : price;
    case spellbindersHat: case armorOfWonder: case dragonScaleShield: return 6500;
    case titansCuirass: return 7000;
    case shacklesOfWar: case magicWand: return 0;
    default: return price;
    }
}

void gear(const Book& game,const AIItem& e,AIItemResult& r)
{
    r.worth=appraise(game,e,r.swap);
    r.collect=e.piece>=0;
}

void retrain(const Book& game,const HeroLevel& event,HeroLevelResult& r)
{
    using namespace skill;
    const auto& hero=event.rival;
    if (event.phase!=Learned || !hero.active || hero.tyrant || !hero.rank) return;
    r.action=Retrain;
    if (!hero.bare) return;
    int skills[28];
    std::copy(std::begin(hero.skills),std::end(hero.skills),skills);
    const int town=event.profession/2;
    const bool combat=town==4 || town==6 || town==7;
    const bool archer=town==2 || town==6;
    const bool tidal=game.has("remagic");
    const auto machine=[](int id) { return id==ballistics || id==artillery || id==firstAid; };
    const auto keep=[&](int id) {
        if (hero.ability==Secondary && (id==hero.subject ||
            (event.warfare && machine(id) && machine(hero.subject)))) return true;
        switch (id) {
        case leadership: return town!=4;
        case diplomacy: return hero.rank==1 && (skills[leadership]>0 || town==3);
        case tactics: return combat;
        case resistance: return town==1;
        case archery: return archer;
        case waterMagic: return tidal;
        case necromancy: return town==4;
        default: return false;
        }
    };
    const auto useful=[&](int id) {
        if (skills[id] || event.forbidden[id]) return false;
        switch (id) {
        case archery: return archer;
        case resistance: return town==1;
        case tactics: return combat;
        case diplomacy: return skills[leadership]>0 && hero.rank==1;
        case airMagic: return hero.ability==Magic && (hero.schools&1)!=0;
        case waterMagic: return tidal || (hero.ability==Magic && (hero.schools&4)!=0);
        case leadership: return town!=4;
        default: return true;
        }
    };
    auto& order=r.study;
    const auto change=[&](int id,int level) {
        skills[id]=level;
        order.skill[order.steps]=id;
        order.level[order.steps++]=level;
    };
    static constexpr int weak[]={scouting,eagleEye,estates,scholar,navigation,ballistics,artillery,firstAid,
        learning,fireMagic,waterMagic,sorcery,luck,tactics,resistance,archery,leadership,diplomacy,necromancy,mysticism};
    static constexpr int strong[]={offence,earthMagic,armorer,archery,wisdom,airMagic,waterMagic,
        pathfinding,logistics,leadership,diplomacy,tactics,resistance,intelligence};
    static constexpr int engines[]={ballistics,artillery,firstAid};
    bool added[28]={};
    for (int old:weak) {
        if (!skills[old] || added[old] || keep(old)) continue;
        for (int next:strong) {
            if (!useful(next)) continue;
            const int mastery=skills[old];
            change(old,0);
            if (event.warfare && machine(old))
                for (int member:engines)
                    if (skills[member]) change(member,0);
            change(next,mastery);
            added[next]=true;
            break;
        }
    }
}

void valuePits(const Book&,const Creature& e,CreatureResult& r)
{
    if (e.id==creature::pitFiend) r.value=bounded(int64_t(r.value)*6/5);
}

// At most one stack can be sacrificed. In a full army it must free
// its own slot. Never pay for a fractional extra demon.
void demons(const Book& game,const AISacrifice& e,AISacrificeResult& r)
{
    if (e.demonHP<=0) return;
    bool room=false;
    int64_t budget=0;
    for (const auto& t:e.army) {
        if (t.unit==creature::pitLord && t.count>0) {
            const int hp=game.measure("rival_recovery",Metric::Power,0,0,t.tier+1);
            budget=std::min(int64_t(INT_MAX)*INT_MAX,budget+int64_t(t.count)*hp);
        }
        if (t.unit<0 || t.unit==creature::demon || t.unit==creature::hornedDemon) room=true;
    }
    if (budget<e.demonHP) return;
    int64_t cost=0;
    for (int i=0;i<7;++i) {
        const auto& t=e.army[i];
        if (t.unit<0 || t.count<=0 || t.hp<=0 || !t.alive || t.tier<0 ||
            t.tier>=(t.faction==3 ? 2 : 5) || t.unit==e.specialty || t.unit==e.specialtyUpgrade ||
            t.unit==creature::demon || t.unit==creature::hornedDemon || t.unit==creature::pitLord) continue;
        const int64_t count=std::min<int64_t>(t.count,budget/t.hp);
        const int gain=bounded(count*t.hp/e.demonHP);
        if (!gain || (!room && count<t.count)) continue;
        const int payment=room ? int((int64_t(gain)*e.demonHP+t.hp-1)/t.hp) : t.count;
        const int64_t whole=int64_t(payment)*t.hp;
        if (gain>r.demons || (gain==r.demons && whole<cost)) {
            cost=whole;
            r.slot=i;
            r.count=payment;
            r.demons=gain;
        }
    }
}

void recover(const Book& game,const ArmyRecovery& e,ArmyRecoveryResult& r)
{
    if (e.phase!=RecoveryPhaseRecover) return;
    const bool field=game.has("rival_recovery");
    const bool aid=e.attacker && game.has("rival_difficulty") &&
                   Rivals::level(e.options.ai) && (e.options.ai&Rivals::Recovery);
    if (game.has("rival_handicaps") && e.attacker && e.beforeMana>=0) r.returnMana=1;
    // The host resolves this once on a winner, before sacrifices. The
    // stronger of two allowances applies to the actual casualties.
    for (int i=0;i<7;++i) {
        const auto& old=e.original[i];
        const auto& now=e.survivors[i];
        if (old.unit<0 || old.tier<0 || (now.unit>=0 && now.unit!=old.unit) ||
            old.count<=now.count) continue;
        const int lost=old.count-now.count;
        if (field)
            r.restore[i]=game.measure("rival_recovery",Metric::Health,lost,0,old.tier+1,0,lost);
        if (aid && now.count>0) {
            const int returned=game.measure("rival_difficulty",Metric::Health,lost,
                                            Rivals::level(e.options.ai),old.tier+1,0,lost);
            r.restore[i]=std::max(r.restore[i],returned);
        }
    }
}

void passage(const Book&,const AdventureEnd& e,AdventureEndResult& r)
{
    if (e.arrived && !e.visit.human && e.visit.object==45) r.task=VisitTaskPassage;
}

void travel(const Book& game,const HeroLevel& e,HeroLevelResult& r)
{
    if (e.phase!=Lessons || !e.rival.active || e.rival.tyrant) return;
    const int first=game.measure("rival_handicaps",Metric::Limit,0,1,0,1);
    if (e.level<first) return;
    r.action=Travel;
    r.study.portal=1;
    r.study.fly=e.level>=game.measure("rival_handicaps",Metric::Limit,0,2,0,first);
}

void wild(const Book& game,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseBegin || !e.first || e.weekday!=1 || e.week<2 || e.week==e.handicapWeek) return;
    if (e.subject==TurnSubjectSummary) {
        r.walk=WalkObjects;
        r.claimWeek=1;
        r.objects.count=1;
        r.objects.rows[0]={54,-1,1,0};
    } else if (e.subject==TurnSubjectObject && e.site.kind==54) {
        const auto& m=e.monster;
        if (m.tier<0 || m.noGrowth || m.count<1 || m.count>=4000 || e.week<(m.tier+1)/2) return;
        const int extra=game.measure("wild_reinforcements",Metric::Growth,m.growth,0,m.tier+1,
                                     e.week>4 ? 1 : 0,4000-m.count);
        if (extra) r.monster.count=m.count+extra;
    }
}

void aggression(const Book&,const Scenario&,ScenarioResult& r)
{
    r.searchDistance=64000;
    r.searchSlot=0;
}

void veterans(const Book& game,const AIStart& e,AIStartResult& r)
{
    r.experience=game.measure("hostile_ai",Metric::Reward,r.experience,e.difficulty,e.level);
}

void targets(const Book& game,const AITown& e,AITownResult& r)
{
    if (!e.rival || !(e.neutral || e.human)) return;
    if (game.has("hostile_ai")) r.value=e.neutral ? 500000 : 5000000;
    if (game.has("town_intelligence")) r.radius=5;
}

// A transfer tops up a shortage. Funds already received cannot ping-pong
// between allies merely because the seats take turns in sequence.
void share(const Book&,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseSettle || e.subject!=TurnSubjectSummary || !computer(e)) return;
    const int team=e.players[e.player].team;
    if (team<0) return;
    static constexpr int reserve[]{20,10,20,10,10,10,5000,10};
    for (int step=1;step<8;++step) {
        const int id=(e.player+step)%8;
        const auto& ally=e.players[id];
        if (!ally.alive || ally.human || ally.team!=team) continue;
        for (int i=0;i<8;++i) {
            const int stock=INT_MAX-ally.capacity[i];
            if (stock>=reserve[i] || e.wallet.resources[i]<=reserve[i]) continue;
            r.transfer.amount[i]=std::min(reserve[i]-stock,e.wallet.resources[i]-reserve[i]);
            r.transfer.enabled=1;
            r.transfer.to=id;
        }
        if (r.transfer.enabled) return;
    }
}

// One weighted ticket among stats that still have room. A capped stat
// cannot silently consume training intended for an eligible classmate.
void primary(const Book& game,const HeroLevel& e,HeroLevelResult& r)
{
    static constexpr int weights[18][4]={
        {2,2,1,1},{1,1,2,2},{1,3,1,1},{0,2,1,3},{1,1,2,2},{0,1,2,3},
        {2,2,1,1},{1,1,2,2},{1,2,2,1},{1,0,2,3},{2,2,1,1},{1,0,3,2},
        {4,0,1,1},{2,1,2,1},{0,4,1,1},{0,2,2,2},{3,1,1,1},{0,0,3,3}
    };
    if (e.phase!=Award || !e.owned || e.human || unsigned(e.profession)>=18) return;
    const int* row=weights[e.profession];
    int total=0;
    for (int i=0;i<4;++i)
        if (e.room[i]>0) total+=row[i];
    if (!total) return;
    const int chance=game.measure("trained_ai",Metric::Chance,0,e.difficulty,e.level);
    if (!chance) return;
    if (chance<10000) {
        // Keep the original four-way draw for a whole number of quarters.
        const int sides=chance%2500 ? 10000 : 4;
        if (game.roll(1,sides)>chance/(10000/sides)) return;
    }
    int ticket=game.roll(1,total);
    for (int i=0;i<4;++i)
        if (e.room[i]>0 && (ticket-=row[i])<=0) {
            r.action=Grant;
            r.gains[i]=1;
            return;
        }
}

bool paid(const Challenge& c)
{
    return Rivals::level(c.ai)>0 && c.day>=Rivals::payday(c.ai);
}

enum AidPass { Supply=1, TownStock, ReplaceDoor };

void aid(const Book& game,const Turn& e,TurnResult& r)
{
    if (e.phase!=TurnPhaseBegin || e.player<0) return;
    const int settings=e.options.ai;
    if (settings<0) return;
    const int start=Rivals::payday(settings), rise=Rivals::rise(settings);
    int level=Rivals::level(settings);
    if (e.subject==TurnSubjectSummary && !e.afterActors) {
        const bool doors=(settings&Rivals::RestrictDoor)!=0;
        r.walk=WalkActors;
        auto& actors=r.actors;
        actors.scope=TurnScopeComputers;
        actors.doors=doors && !e.players[e.player].human ? DoorOrderClosed : DoorOrderOpen;
        if (e.receipts.assisted==e.day) return;
        actors.claim=1;
        if (level && level<5 && rise==e.day && rise>=start) {
            actors.publish=1;
            actors.ai=(settings&~Rivals::Tier)|(++level);
        }
        const bool opening=e.day==1 && level && (settings&Rivals::Opening);
        if ((level && e.day>=start) || opening) actors.passes[actors.count++]={0,Supply};
        if (opening) actors.passes[actors.count++]={1,TownStock};
        if (doors) actors.passes[actors.count++]={0,ReplaceDoor};
        return;
    }
    if (!paid(e.options)) return;
    const auto& bonus=Rivals::allowance(level);
    if (!computer(e)) {
        if (e.subject==TurnSubjectSummary && e.interactive && e.receipts.notice!=e.day &&
            (e.day==start || e.day==rise)) {
            label(r.chat,std::string("Computer aid is now ")+bonus.name+".");
            r.dailyNotice=1;
        }
        return;
    }
    if (e.subject==TurnSubjectSummary) {
        if (e.memory[0]!=e.day && e.receipts.paid!=e.day) r.walk=WalkHeroesThenSummary;
    } else if (e.subject==TurnSubjectHero && e.memory[0]!=e.day) {
        r.hero.movement=game.measure("rival_difficulty",Metric::Duration,0,level,e.hero.level,
                                    0,INT_MAX-std::max(0,e.hero.movement));
        r.memory[0]={1,e.day};
    } else if (e.subject==TurnSubjectAfterHeroes) {
        for (int i=0;i<=resource::gold;++i)
            r.payment.change[i]=std::min(i==resource::gold ? bonus.gold : bonus.supplies,
                                         INT_MAX-std::max(0,e.wallet.resources[i]));
        r.memory[0]={1,e.day};
    }
}

void supply(const Book& game,const TurnActor& e,TurnActorResult& r)
{
    const auto& c=e.options;
    const int level=Rivals::level(c.ai);
    const auto& row=Rivals::allowance(level);
    const auto& h=e.hero;
    if (e.token==TownStock) {
        r.action=ActorActionGrow;
        for (int i=0;i<3;++i)
            if (e.town.dwelling[i])
                r.troops[i]=std::min(SHRT_MAX-e.town.population[i],row.dwelling[i]+(c.doubled ? 50 : 0));
    } else if (e.token==ReplaceDoor && h.spells[DimensionDoor]) {
        r.action=ActorActionExchange;
        r.forget=DimensionDoor;
        r.count=1;
        r.spells[0]=Fly;
    } else if (e.token==Supply) {
        if (e.cursor) {
            // Giving experience can raise Knowledge or Intelligence.
            r.action=ActorActionMagic;
            const int room=std::max(0,std::min(SHRT_MAX,h.maxMana)-h.mana);
            r.mana=game.measure("rival_difficulty",Metric::Power,0,level,h.level,0,room);
            if (c.ai&Rivals::Lessons) {
                r.book=1;
                r.count=4;
                r.spells[0]=Slow;
                r.spells[1]=Cure;
                r.spells[2]=Curse;
                r.spells[3]=Haste;
            }
            return;
        }
        r.action=ActorActionSupply;
        const bool daily=paid(c);
        const bool start=c.day==1 && (c.ai&Rivals::Opening);
        for (int i=0;i<7;++i) {
            const auto& stack=e.army[i];
            if (stack.count<=0 || unsigned(stack.level)>=7) continue;
            int extra=0;
            if (start && stack.level<2 && stack.count<100) extra=row.opening+(c.doubled ? 75 : 0);
            if (daily && (level==5 || c.day%2==0))
                extra+=game.measure("rival_difficulty",Metric::Growth,0,level,stack.level+1,
                                    0,INT_MAX-stack.count-extra);
            r.troops[i]=extra;
        }
        if (daily) {
            const int limit=e.levelLimit>0 ? std::min(e.levelLimit,74) : 74;
            if (h.level<limit)
                r.experience=game.measure("rival_difficulty",Metric::Reward,0,level,h.level,
                                          0,INT_MAX-std::max(0,h.experience));
            r.cursor=1;
        }
    }
}

void extraLevels(const Book& game,const HeroLevel& e,HeroLevelResult& r)
{
    if (e.phase!=Lessons || !e.rival.active || !paid(e.rival.options)) return;
    const int n=Rivals::level(e.rival.options.ai);
    int remaining=n/2+(n%2 ? game.roll(0,1) : 0);
    while (remaining--) {
        int stats[4], count=0;
        for (int i=0;i<4;++i)
            if (e.room[i]>r.gains[i]) stats[count++]=i;
        if (!count) return;
        ++r.gains[stats[game.roll(0,count-1)]];
        r.action=Grant;
    }
}

void officers(const Book&,const OfficerStats& e,OfficerStatsResult& r)
{
    const int n=Rivals::level(e.options.ai);
    if (!e.ai || !e.commander || !n) return;
    const int divisor=paid(e.options) ? 1 : 2;
    const auto increase=[&](int value,int percent) {
        return bounded(int64_t(value)*(100+percent/divisor)/100);
    };
    auto& t=r.stats;
    t.attack=bounded(int64_t(t.attack)+Rivals::allowance(n).attack/divisor);
    t.defense=bounded(int64_t(t.defense)+(5+5*n)/divisor);
    t.hp=increase(t.hp,50+50*n);
    t.low=increase(t.low,25+25*n);
    t.high=increase(t.high,25+25*n);
    r.clear=1;
}

void difficultyNote(const Book&,const DifficultyMenu& e,DifficultyMenuResult& r)
{
    const int plan=e.options.ai;
    const int n=Rivals::level(plan);
    std::string text=std::string("Computer aid: ")+Rivals::allowance(n).name;
    if (n) {
        text+=" from day "+std::to_string(Rivals::payday(plan));
        if (Rivals::rise(plan)>e.options.day && n<5)
            text+=", increasing on day "+std::to_string(Rivals::rise(plan));
    }
    if (!e.note) text+=e.locked ? ". Review again tomorrow." : ". Change settings for tomorrow?";
    label(r.text,text);
}

void options(const Book&,const ScreenCommand& e,ScreenCommandResult& r)
{
    if (e.down && e.device==InputRight && e.screen==0 && e.role==TargetSystemOptions) {
        r.action=RequestPanel;
        r.panel=OpenDifficulty;
    }
}

void training(const Book&,const TrainingRates& e,TrainingRatesResult& r)
{
    r.custom=1;
    int* columns[]={&r.rates.army,&r.rates.garrison,&r.rates.base,&r.rates.human};
    for (int i=0;i<4;++i)
        if (e.saved[i]>=0 && e.saved[i]<=10000) *columns[i]=e.saved[i];
}

void trainingMenu(const Book&,const TrainingMenu& e,TrainingMenuResult& r)
{
    const auto rate=[](int n) { return std::to_string(n)+"%"; };
    r.box.kind=BoxRadio;
    label(r.box.text,"Troop training\nField armies, town garrisons, base points and human battles");
    label(r.box.rows[0],"Follow map difficulty");
    label(r.box.rows[1],"No computer drills");
    label(r.box.rows[2],"Normal    100% field, 10% garrison, 50 base");
    for (int i=3;i<=6;++i)
        label(r.box.rows[i],rate((i-1)*100)+" field, "+rate((i-2)*25)+" garrison, "+std::to_string((i-2)*100)+" base");
    label(r.box.rows[7],"Custom    "+rate(e.values[0])+", "+rate(e.values[1])+", "+
          std::to_string(e.values[2])+", "+rate(e.values[3]));
    r.box.count=8;
    label(r.title,"Field %   Garrison %   Base XP   Human %");
    label(r.prompts[0],"Enter four integers from 0 to 10000, separated by spaces. Zero disables a rate.");
    label(r.wrong,"Training unchanged. Enter four numbers between 0 and 10000.");
}
}

void ai(Book& b)
{
    b.system("strategy",founder);
    b.system("rival_loadouts",gear);
    b.system("rival_recovery",retrain,valuePits,demons,passage);
    b.metrics("rival_recovery",{Metric::Power,Metric::Health});
    b.system("rival_handicaps",travel);
    b.metrics("rival_handicaps",{Metric::Limit});
    b.system("evening_refill");
    b.system("wild_reinforcements",wild);
    b.metrics("wild_reinforcements",{Metric::Growth});
    b.system("tavern_draft");
    b.system("sponsored_draft");
    b.system("supply_lines");
    b.system("sponsored_upgrades");
    b.system("hostile_ai",aggression,veterans);
    b.metrics("hostile_ai",{Metric::Reward});
    b.system("town_intelligence");
    b.system("team_funds",share);
    b.system("trained_ai",primary);
    b.metrics("trained_ai",{Metric::Chance});
    b.system("rival_difficulty",aid,supply,extraLevels,officers,difficultyNote);
    b.metrics("rival_difficulty",{Metric::Duration,Metric::Power,Metric::Growth,Metric::Reward,Metric::Health});
    b.system("army_training",training,trainingMenu);

    const bool draftEnabled=b.has("tavern_draft") || b.has("sponsored_draft");
    const bool supplyEnabled=b.has("supply_lines") || b.has("sponsored_upgrades");
    const bool ranked=draftEnabled || supplyEnabled || b.has("strategy") ||
                      b.has("rival_loadouts") || b.has("rival_recovery");
    if (ranked) {
        b.add("strategy",ranking);
        b.add("strategy",plan);
    }
    if (draftEnabled) {
        b.add("tavern_draft",draft);
        b.add("tavern_draft",recruit);
    }
    if (supplyEnabled) b.add("supply_lines",consolidate);
    if (b.has("rival_difficulty") || b.has("rival_handicaps") || b.has("rival_recovery"))
        b.add("rival_support",recover);
    if (b.has("hostile_ai") || b.has("town_intelligence"))
        b.add("hostile_ai",targets);
    if (b.has("rival_difficulty") || b.has("army_training"))
        b.add("rival_setup",options);

    // The host equips the ranked roster before considering recruits.
    b.priority("strategy",onTurn,1599);
    b.priority("tavern_draft",onTurn,1597);
    b.priority("wild_reinforcements",onTurn,1600);
    b.priority("rival_difficulty",onTurn,1200);
    b.priority("rival_difficulty",onHeroLevel,490);
    b.priority("rival_handicaps",onHeroLevel,485);
    b.priority("trained_ai",onHeroLevel,450);
    b.priority("rival_recovery",onHeroLevel,400);
    b.priority("army_training",onTrainingRates,-100);
}
}
