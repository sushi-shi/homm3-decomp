#include "book.h"
#include "companions.h"
#include "../../include/Game/era_abyss.h"
#include "../../include/Game/era_fate.h"
#include "../../include/Game/era_repairs.h"
#include "../../include/Game/spell_type.h"

#include <climits>
#include <iterator>

namespace Era::Native {
namespace {
// A chapter selects the parts of the old record it understands. A hero
// reserved for a later chapter can still be waiting for an owner.
void campaignHero(const Book& b, const CampaignHero& e, CampaignHeroResult& r)
{
    if (e.actor.arriving && e.actor.owner<0) return;
    r.primary=b.selected("custom_primary") && !b.selected("third_class");
    r.scholar=b.selected("experience_exchange");
    r.mastery=b.selected("advanced_classes");
    r.commander=commandersActive(b);
    r.reborn=!e.actor.arriving && (b.selected("mortal_heroes") || b.selected("bounty_hunting"));
    const auto& h=e.hench;
    r.henchman=h.campaign;
    r.banner=h.campaign && h.enhanced && h.banners && (e.actor.arriving || h.free) &&
             e.banner>=1 && e.banner<=9;
}

void campaignEquipment(const Book&, const CampaignEquipment& e, CampaignEquipmentResult& r)
{
    if (e.actor.arriving && e.actor.owner<0) return;
    // The hero owns the upgrades. Extra copies follow the original
    // machine only when it survived the chapter's artifact filter.
    r.upgrades=e.levels;
    for (int i=0;i<3;++i)
        r.copies[i]=e.numbers && e.worn[i] && (!e.actor.arriving || (e.retained[i] && e.equipped[i]));
}

void enter(const Book&, const AdventureEnter& e, AdventureEnterResult& r)
{
    switch (e.visit.object) {
    case MONSTER: r.task=EntryTaskMonsters; break;
    case SEPULCHER: case DERELICT_SHIP: case SHIPWRECK: r.task=EntryTaskRemember; break;
    }
}

void depart(const Book&, const AdventureEnd& e, AdventureEndResult& r)
{
    if (!e.arrived) return;
    switch (e.visit.object) {
    case MONSTER:
        r.task=VisitTaskMonsters;
        r.forget=e.remaining!=MONSTER;
        break;
    case LITH_TWOWAY:
        if (!e.visit.human) r.task=VisitTaskPassage;
        break;
    case BLACK_MARKET: case REFUGEE_CAMP:
        r.task=VisitTaskRemember;
        break;
    }
}

// Curse numbers are part of the hero's saved list. Only a plain
// Pyramid counts, and each map sold by a Cartographer has its own ban.
int visitCurse(const Adventure& site)
{
    switch (site.object) {
    case WATER_WHEEL: return 22;
    case CREATURE_GENERATOR_1: case CREATURE_GENERATOR_4:
    case RANDOM_DWELLING: case RANDOM_DWELLING_LVL: case RANDOM_DWELLING_FACTION: return 23;
    case ARENA: return 24;
    case POWER_SCHOOL: return 25;
    case GARDEN_OF_REVELATION: return 26;
    case TRAINING_GROUNDS: return 27;
    case LIBRARY: return 28;
    case DEFENSE_TOWER: return 29;
    case MERC_CAMP: return 30;
    case MAGIC_SCHOOL: return 31;
    case UNIVERSITY: return 32;
    case WAR_SCHOOL: return 33;
    case WITCH_HUT: return 34;
    case UNDERGROUND_GATE: return 35;
    case TREASURE_CHEST: return 36;
    case MYSTICAL_GARDEN: return 37;
    case RESOURCE: return 38;
    case THIEVES_DEN: return 39;
    case FOUNTAIN_OF_YOUTH: return 40;
    case SEPULCHER: return 41;
    case HILL_FORT: return 42;
    case SHRINE1: case SHRINE2: case SHRINE3: return 43;
    case LIGHTHOUSE: return 44;
    case CARTOGRAPHER: {
        static constexpr int charts[]={47,45,46};
        return unsigned(site.subtype)<std::size(charts) ? charts[site.subtype] : 0;
    }
    case BLACK_MARKET: return 48;
    case LITH_ONEWAY_ENTRANCE: case LITH_ONEWAY_EXIT: return 49;
    case OBELISK: return 50;
    case PILLAR_OF_FIRE: return 51;
    case TRADING_POST: return 52;
    case PYRAMID: return site.subtype==0 ? 53 : 0;
    case PRISON: return 54;
    case OBSERVATORY: return 55;
    case SANCTUARY: return 56;
    case SCHOLAR: return ScholarForbidden;
    case STABLES: return 58;
    case TREE_OF_KNOWLEDGE: return 59;
    case TAVERN: return 60;
    case MAGIC_WELL: return 61;
    case WHIRLPOOL: return 62;
    default: return 0;
    }
}

bool blocked(const Adventure& site, const AdventureAccess& gate)
{
    if (gate.haunted) {
        const int player=site.wallet.player;
        if (gate.garrison && gate.owner==player) return false;
        const int age=site.day-gate.destroyed;
        return age<gate.duration || (age==gate.duration && gate.destroyer!=player);
    }
    const int curse=visitCurse(site);
    return curse && gate.fates[curse];
}

void sphinx(const Book& b, const Visit& e, VisitResult& r)
{
    if (e.site<10 || e.site>13 || !e.riddles) return;
    r.reply=VisitReplyClaim;
    if (!e.phase) {
        constexpr int effort=1280;
        r.action=VisitRiddle;
        r.phase=1;
        r.riddle=b.roll(0,e.riddles-1);
        if (e.human && e.movement<effort) r.reply=VisitReplyRefuse;
        else r.movement=std::max(0,e.movement-effort);
        return;
    }

    struct Gift { int kind, low, high; };
    static constexpr Gift blessings[]={
        {GainsRare,1,3},{GainsMana,1,3},{GainsExperience,50,200},{GainsWood,1,6},
        {GainsOre,1,6},{GainsGems,1,2},{GainsMercury,1,2},{GainsSulfur,1,2},
        {GainsCrystal,1,2},{GainsGold,100,500},{GainsWoodAndOre,1,4},{Hastened,100,500}
    };
    static constexpr Gift curses[]={
        {Dazzled,0,0},{LockedPlace,-1,-1},{NoFollowers,0,0},{LosesGold,100,500},
        {LosesMana,1,3},{ShortSighted,0,0},{Slowed,100,300}
    };
    Gift gift;
    if (e.choice==1) {
        gift=blessings[b.roll(0,int(std::size(blessings))-1)];
    } else {
        // Each of the 41 forbidden visits has the weight of one curse.
        constexpr int count=int(std::size(curses));
        const int choice=b.roll(0,count+40);
        gift=choice<count ? curses[choice] : Gift{22+choice-count,0,0};
    }
    r.action=VisitFate;
    r.fate={gift.kind,b.roll(gift.low,gift.high),b.roll(1,7)};
}

constexpr int tuition=1000, lesson=2000, spellPrice=2000;
constexpr int spellPicture=9, experiencePicture=17;

bool shrine(const Adventure& site)
{
    return site.object>=SHRINE1 && site.object<=SHRINE3;
}

// The same availability decision drives the visit text, the AI quote
// and the grant. Indices into the message sheet differ between sites.
int shrineStatus(const AdventureOffer& e)
{
    if (e.spells[0].known) return 1;
    if (!e.book) return 2;
    if (e.visit.object==SHRINE2 && e.visit.subtype>0 && e.visit.level<15) return 3;
    return e.spells[0].level>e.wisdom+2 ? 4 : 0;
}

int academyStatus(const AdventureOffer& e)
{
    if (e.used) return 1;
    return e.visit.subtype==Gazebo && e.visit.wallet.resources[resource::gold]<tuition ? 2 : 0;
}

struct Shelves {
    int status=0;
    int count=0;
    int slot[2]={};
};

Shelves market(const AdventureOffer& e)
{
    Shelves result;
    bool empty=true, known=true;
    for (int i=0;i<2;++i) {
        const auto& s=e.spells[i];
        if (s.id<0) continue;
        empty=false;
        if (s.known) continue;
        known=false;
        if (s.level<=e.wisdom+2) result.slot[result.count++]=i;
    }
    if (e.used) result.status=6;
    else if (empty) result.status=1;
    else if (!e.book) result.status=4;
    else if (known) result.status=5;
    else if (!result.count) result.status=3;
    else if (e.visit.wallet.resources[resource::gold]<spellPrice) result.status=2;
    return result;
}

int bounded(int64_t amount)
{
    return int(std::clamp<int64_t>(amount,INT_MIN,INT_MAX));
}

int siteValue(const AdventureOffer& e)
{
    const int64_t xp=e.experienceValue, gold=e.goldValue;
    if (shrine(e.visit))
        return e.spells[0].id>=0 && !shrineStatus(e) ? e.spells[0].value : 0;
    if (e.visit.subtype==SpellMarket) {
        const auto shelf=market(e);
        if (shelf.status) return 0;
        int64_t worth=0;
        for (int i=0;i<shelf.count;++i) worth+=e.spells[shelf.slot[i]].value;
        return bounded(worth>0 ? worth-gold*spellPrice/10000 : worth);
    }
    if (academyStatus(e)) return 0;
    if (e.visit.subtype==Colosseum) return bounded(xp*2*e.experienceIncrement/10000);
    return bounded((xp*lesson-gold*tuition)/10000);
}

void query(const Book&, const AdventureQuery& e, AdventureQueryResult& r)
{
    const auto& site=e.offer.visit;
    if (e.purpose==QueryPurposeAccess) {
        r.handled=1;
        r.blocked=blocked(site,e.access);
    } else if (e.purpose==QueryPurposeValue && (shrine(site) || (site.object==AbyssPlace &&
               (site.subtype==SpellMarket || site.subtype==Colosseum || site.subtype==Gazebo)))) {
        r.handled=1;
        r.value=siteValue(e.offer);
    }
}

void learn(const AdventureUse& e, AdventureUseResult& r)
{
    const auto& spell=e.offer.spells[0];
    if (spell.id<0) {
        r.mode=AdventureRefuse;
        return;
    }
    const int status=shrineStatus(e.offer);
    std::string text=std::string(e.messages[0])+"{"+spell.name+"}.";
    if (status) {
        r.mode=AdventureRefuse;
        r.see=1;
        text+=e.messages[status];
    } else {
        r.mode=AdventureGive;
        r.options[0].id=1;
        r.options[0].change.teach=1;
        r.options[0].change.mark=VisitMarkSeen;
        r.pictures[0]={spellPicture,spell.id};
    }
    label(r.text,text);
}

void sellSpell(const AdventureUse& e, AdventureUseResult& r)
{
    const auto shelf=market(e.offer);
    label(r.text,std::string("{")+e.title+"}"+e.messages[shelf.status]);
    r.mode=shelf.status ? AdventureRefuse : AdventureChoose;
    if (shelf.status) return;
    for (int i=0;i<shelf.count;++i) {
        // The second shelf can be the only offer. Its identity survives
        // removal of the first one from the displayed choices.
        const int slot=shelf.slot[i];
        const auto& spell=e.offer.spells[slot];
        auto& option=r.options[i];
        option.id=slot+1;
        option.change.teach=slot+1;
        option.change.mark=VisitMarkUsed;
        option.change.take=1;
        option.change.payment.change[resource::gold]=-spellPrice;
        r.pictures[i]={spellPicture,spell.id};
        if (spell.value>0) r.pick=option.id;
    }
}

void academy(const AdventureUse& e, AdventureUseResult& r)
{
    const int answer=academyStatus(e.offer);
    label(r.text,std::string("{")+e.title+"}"+e.messages[answer]);
    if (answer) {
        r.mode=AdventureRefuse;
        return;
    }
    if (e.offer.visit.subtype==Colosseum) {
        r.mode=AdventureChoose;
        r.pick=e.offer.primary[3]<e.offer.primary[2] ? 2 : 1;
        for (int i=0;i<2;++i) {
            r.options[i].id=i+1;
            r.options[i].change.mark=VisitMarkUsed;
            r.options[i].change.primary[i+2]=2;
            r.pictures[i]={33+i,2};
        }
    } else {
        const int xp=bounded(int64_t(e.offer.experienceFactor)*lesson/10000);
        r.mode=AdventureConfirm;
        r.pick=r.options[0].id=1;
        r.options[0].change.mark=VisitMarkUsed;
        r.options[0].change.experience=xp;
        r.options[0].change.payment.change[resource::gold]=-tuition;
        r.pictures[0]={experiencePicture,xp};
        r.pictures[1]={resource::gold,-100000-tuition};
    }
}

void pickup(const AdventureUse& e, AdventureUseResult& r)
{
    const auto& goods=e.goods;
    if (unsigned(goods.resource)>resource::mithril) return;
    const int amount=goods.quantity*goods.unit;
    auto& first=r.options[0];
    first.id=1;
    first.change.mark=VisitMarkPickup;
    first.change.payment.change[goods.resource]=amount;
    if (goods.kind==GoodsPile) {
        r.mode=AdventureGive;
        if (*goods.notice) {
            label(r.text,goods.notice);
            r.pictures[0]={goods.resource,goods.noticeAmount};
        }
        return;
    }
    const int xp=std::max(0,bounded(int64_t(amount-500)*e.offer.experienceFactor/10000));
    const auto gold=int64_t(amount)*e.offer.goldValue/10000;
    const auto training=int64_t(xp)*e.offer.experienceValue/10000;
    r.mode=AdventureSelect;
    r.pick=gold>training ? 1 : 2;
    label(r.text,*goods.prompt ? goods.prompt : e.messages[0]);
    r.options[1].id=2;
    r.options[1].change.mark=VisitMarkPickup;
    r.options[1].change.experience=xp;
    r.pictures[0]={resource::gold,amount};
    r.pictures[1]={experiencePicture,xp};
}

void use(const Book&, const AdventureUse& e, AdventureUseResult& r)
{
    const auto& site=e.offer.visit;
    if (e.harvest.cached) {
        r.mode=AdventureGive;
        r.pick=r.options[0].id=1;
        r.options[0].change.harvest.collect=1;
    } else if (e.goods.kind==GoodsPile || (e.goods.kind==GoodsChest && site.subtype==0)) {
        pickup(e,r);
    } else if (shrine(site)) {
        learn(e,r);
    } else if (site.object==AbyssPlace) {
        if (site.subtype==SpellMarket) sellSpell(e,r);
        else if (site.subtype==Colosseum || site.subtype==Gazebo) academy(e,r);
    }
}

// Dragonheart uses the magic terrain first, with an independent one-in-ten
// chance to draw from every kind. The inclusive roll 100 falls on the last kind.
int dragon(const Book& b, int terrain, int magic)
{
    using namespace creature;
    static constexpr int any[]={greenDragon,goldDragon,diamondDragon,redDragon,blackDragon,darknessDragon,
        boneDragon,ghostDragon,bloodDragon,dracolich,gorynych,faerieDragon,rustDragon,crystalDragon,azureDragon};
    if (b.roll(1,100)>90) return any[b.roll(0,int(std::size(any))-1)];

    struct Dragon { int unit, upper; };
    static constexpr Dragon all[]={
        {greenDragon,10},{redDragon,20},{blackDragon,30},{goldDragon,40},{boneDragon,50},{ghostDragon,60},
        {darknessDragon,65},{diamondDragon,70},{bloodDragon,75},{dracolich,80},
        {crystalDragon,85},{faerieDragon,90},{rustDragon,95},{azureDragon,101}
    };
    static constexpr Dragon dead[]={{boneDragon,45},{ghostDragon,70},{bloodDragon,90},{dracolich,101}};
    static constexpr Dragon fire[]={{redDragon,60},{blackDragon,80},{darknessDragon,90},{rustDragon,101}};
    static constexpr Dragon forest[]={{greenDragon,70},{goldDragon,90},{diamondDragon,101}};
    static constexpr Dragon snow[]={{boneDragon,25},{ghostDragon,45},{azureDragon,65},
                                    {crystalDragon,80},{diamondDragon,90},{rustDragon,101}};
    static constexpr Dragon swamp[]={{gorynych,50},{greenDragon,85},{rustDragon,101}};
    static constexpr Dragon rare[]={{faerieDragon,30},{rustDragon,55},{crystalDragon,80},{azureDragon,101}};
    static constexpr Dragon faerie[]={{faerieDragon,101}}, rust[]={{rustDragon,101}};
    static constexpr const Dragon* ground[]={dead,all,forest,snow,swamp,all,fire,fire,all,all};
    static constexpr const Dragon* enchanted[]={all,faerie,dead,forest,dead,rare,all,fire,rust,faerie};

    const Dragon* row=unsigned(magic)<std::size(enchanted) ? enchanted[magic] :
                      unsigned(terrain)<std::size(ground) ? ground[terrain] : all;
    const int roll=b.roll(0,100);
    while (roll>=row->upper) ++row;
    return row->unit;
}

void relic(const Book& b, const BattleRelic& e, BattleRelicResult& r)
{
    enum { Towers, Morale, Summon };
    if (e.item==item::goldTowerArrow && e.moment==Towers) {
        r.shots=e.defending ? 2+e.ballistics : 0;
    } else if (e.item==item::dragonheart) {
        if (e.moment==Morale) r.cheerful=e.dragon;
        if (e.moment==Summon) {
            r.unit=dragon(b,e.terrain,e.magic);
            r.health=std::max(1,e.level*100);
        }
    }
}

// Magic Wand targets two worn slots according to its own position. Each
// table uses descending inclusive thresholds after the 12-bit roll.
struct Choice { int item, minimum; };
struct Slot { int slot, modulus; const Choice* choices; };
struct Wand { int position; Slot targets[2]; };

const Wand* wand(const Turn& e)
{
    static constexpr Choice heads[]={{19,25},{21,19},{20,16},{22,13},{23,10},{123,7},{24,5},{44,3},{124,1},{36,0}};
    static constexpr Choice necks[]={{102,41},{66,38},{57,35},{101,32},{104,29},{108,26},{105,23},{106,20},
        {103,17},{100,14},{107,11},{54,8},{97,6},{71,4},{76,2},{43,1},{33,0}};
    static constexpr Choice weapons[]={{7,27},{9,21},{8,17},{10,13},{11,9},{12,6},{38,3},{35,1},{128,0}};
    static constexpr Choice shields[]={{13,25},{15,18},{14,14},{16,10},{17,6},{18,3},{39,1},{34,0}};
    static constexpr Choice rings[]={{67,21},{70,17},{113,14},{110,11},{69,8},{77,6},{45,4},{37,2},{95,1},{94,0}};
    static constexpr Choice armor[]={{25,12},{27,9},{26,7},{28,5},{29,3},{30,2},{40,1},{31,0}};
    static constexpr Choice boots[]={{59,12},{98,9},{41,6},{56,3},{32,1},{90,0}};
    static constexpr Choice cloaks[]={{68,19},{58,15},{99,12},{109,9},{42,7},{83,5},{55,3},{78,1},{72,0}};
    static constexpr Choice trinkets[]={{114,83},{115,79},{116,75},{117,71},{112,67},{93,63},{92,59},
        {91,55},{79,51},{80,47},{81,43},{82,39},{60,36},{61,33},{62,30},{111,27},{96,24},{73,21},
        {74,18},{75,15},{125,12},{126,9},{86,7},{87,5},{88,3},{89,1},{127,0}};
    static constexpr Wand pairs[]={
        {9,{{0,35,heads},{2,44,necks}}}, {10,{{3,33,weapons},{4,31,shields}}},
        {11,{{6,27,rings},{7,27,rings}}}, {12,{{5,17,armor},{8,17,boots}}},
        {18,{{1,25,cloaks},{12,87,trinkets}}}
    };
    for (const auto& pair:pairs)
        if (e.hero.inventory.body[pair.position]==item::magicWand) return &pair;
    return nullptr;
}

void gifts(const Book& b, const Turn& e, TurnResult& r)
{
    if (e.phase!=TurnPhaseBegin || e.player<0) return;
    if (e.subject==TurnSubjectSummary) {
        r.walk=WalkHeroes;
        return;
    }
    if (e.subject!=TurnSubjectHero) return;
    const Wand* pair=e.relics[0] && !b.selected("advanced_classes") ? wand(e) : nullptr;
    if (e.step==0 || e.step==3) {
        // One gem per hero, after the blessings. Clear a negative
        // balance in at most two signed payments, even at INT_MIN.
        const int gems=e.wallet.resources[resource::gems];
        if (gems<INT_MAX) {
            for (const auto& stack:e.army) {
                if (stack.unit!=creature::diamondDragon) continue;
                r.payment.change[resource::gems]=gems==INT_MIN ? INT_MAX : std::max(1,-gems);
                r.step=gems==INT_MIN ? 3 : pair ? 1 : 0;
                return;
            }
        }
    }
    if (!pair) return;
    for (int i=e.step==2 ? 1 : 0;i<2;++i) {
        const Slot& target=pair->targets[i];
        if (unsigned(e.hero.inventory.body[target.slot])>item::armageddonsBlade) continue;
        const int roll=b.roll(0,4095)%target.modulus;
        const Choice* choice=target.choices;
        while (roll<choice->minimum) ++choice;
        r.equip={target.slot,choice->item};
        // A reserved item can stop this sequence. Wait for the host to
        // accept slot one before drawing a replacement for slot two.
        if (i==0) r.step=2;
        return;
    }
}

void calendar(const Book& b, const Turn& e, TurnResult& r)
{
    if (e.phase!=TurnPhaseDay || e.weekday!=1 || e.afterActors || e.subject!=TurnSubjectSummary ||
        !e.relics[2] || b.selected("advanced_classes")) return;
    r.walk=WalkActors;
    r.actors.scope=TurnScopeAll;
    r.actors.count=1;
}

void prayer(const Book& b, const TurnActor& e, TurnActorResult& r)
{
    if (e.subject!=ActorSubjectHero) return;
    const auto& body=e.hero.inventory.body;
    if (std::find(std::begin(body),std::end(body),item::monstersPower)==std::end(body)) return;
    // Two stacks of one creature give it two chances.
    int tickets[7], count=0;
    for (int i=0;i<7;++i)
        if (e.army[i].unit>=0) tickets[count++]=i;
    if (count) {
        r.action=ActorActionBless;
        r.slot=tickets[b.roll(0,count-1)];
    }
}

void auras(const Book&, const Scenario& e, ScenarioResult& r)
{
    if (!e.expanded) return;
    r.classic.auras[0]={creature::supremeArchangel,MoraleAura,1};
    r.classic.auras[1]={creature::hellBaron,LuckPenalty,1};
}

void opening(const Book&, const BattlePrepare& e, BattlePrepareResult& r)
{
    if (e.stage!=0 || (!e.leftHuman && !e.rightHuman)) return;
    // The response reserves zero for keeping the current mode.
    r.mode=e.tutorial || (e.leftHuman && e.rightHuman) ? 1 : 1+e.preference;
}

void results(const Book&, const BattleResult& e, BattleResultResult& r)
{
    if (e.stage==2 && e.eligible) r.replay=1;
}

void captions(const Book& b, const SpellDefinition& e, SpellDefinitionResult& r)
{
    if (unsigned(e.id)>=kNumSpells) return;
    auto& caption=r.caption;
    switch (e.id) {
    case eSpellMagicBolt: case eSpellIceRay: case eSpellLightningBolt: case eSpellDecay:
    case eSpellChainLightning: case eSpellSpontaneousCombustion: case eSpellFireblast:
    case eSpellMeteorShower: case eSpellTitansLightningBolt: caption.aim=AimDamage; break;
    case eSpellCure: caption.aim=AimCure; break;
    case eSpellResurrection: caption.aim=AimRevive; break;
    case eSpellAnimateDead: caption.aim=AimAnimate; break;
    case eSpellSacrifice: caption.aim=AimSacrifice; break;
    case eSpellTeleport: caption.aim=AimTeleport; break;
    case eSpellRemoveObstacle: caption.aim=AimObstacle; break;
    default: caption.aim=AimPlain; break;
    }
    if (b.selected("advanced_classes")) {
        caption.book=BookLineStock;
        return;
    }
    switch (e.id) {
    case eSpellLandMine: caption.book=BookLineMine; break;
    case eSpellFireWall: caption.book=BookLineDamage; break;
    case eSpellChainLightning: caption.book=BookLineChain; break;
    case eSpellCure: caption.book=BookLineHeal; break;
    case eSpellResurrection: case eSpellAnimateDead: caption.book=BookLineRise; break;
    case eSpellHypnotize: caption.book=BookLineHypnotize; break;
    default:
        if (e.id>=eSpellSummonFireElemental && !b.selected("remagic")) caption.book=BookLineSummon;
        else caption.book=r.damage ? BookLineDamage : BookLinePlain;
        break;
    }
}

std::string amount(int64_t n)
{
    if (n>=10000000) return std::to_string(n/1000000)+"M";
    if (n>=10000) return std::to_string(n/1000)+"k";
    return std::to_string(n);
}

std::string interval(int64_t lo, int64_t hi)
{
    return lo==hi ? amount(lo) : amount(lo)+"-"+amount(hi);
}

int64_t casualties(const SpellPreview& p, int damage)
{
    if (damage>=p.total) return p.count;
    const int hp=std::max(1,p.health);
    return p.count-(int64_t(p.total)-damage+hp-1)/hp;
}

void hint(const Book&, const ScreenHint& e, ScreenHintResult& r)
{
    if (e.kind!=HintSpell) return;
    const auto& p=e.preview;
    const int hp=std::max(1,p.health);
    const int64_t lost=int64_t(p.start)-p.count, wounds=int64_t(p.start)*p.health-p.total;
    // Fill the top creature's wound before counting anyone raised.
    const int64_t raised=p.low>=wounds ? lost :
        (std::max<int64_t>(0,int64_t(p.low)-p.wound)+hp-1)/hp;
    std::array<std::string,5> fields;
    switch (p.line) {
    case PreviewLineBook: fields={std::to_string(p.low)}; break;
    case PreviewLineHit:
        fields={e.name,p.unit,interval(p.low,p.high),interval(casualties(p,p.low),casualties(p,p.high))};
        break;
    case PreviewLineRise: fields={e.name,p.unit,amount(p.low),amount(raised)}; break;
    case PreviewLineHeal: fields={p.unit,amount(std::min(p.low,p.wound))}; break;
    case PreviewLineLoss: fields={p.unit,amount(wounds),amount(lost)}; break;
    case PreviewLineSacrifice: fields={p.unit,amount(p.low),amount(wounds),amount(raised),amount(lost)}; break;
    case PreviewLineRaise: fields={amount(p.low),p.unit}; break;
    default: return;
    }

    // Expand only SpDescr's placeholders. A percent sign in a creature
    // name never becomes a second formatting instruction.
    std::string message;
    size_t index=0;
    for (const char* ch=p.pattern;*ch;++ch) {
        if (*ch=='%' && ch[1]=='%') {
            message+='%';
            ++ch;
        } else if (*ch=='%' && (ch[1]=='s' || ch[1]=='d' || ch[1]=='i')) {
            if (index<fields.size()) message+=fields[index++];
            ++ch;
        } else message+=*ch;
    }
    if (message.size()<sizeof r.message) label(r.message,message);
}
}

void essentials(Book& b)
{
    if (b.enabled.empty()) return;
    b.add("campaign",campaignHero);
    b.add("campaign",campaignEquipment);

    // Feature-specific offers and site replacements take precedence.
    b.add("visits",enter);
    b.add("visits",depart);
    b.add("visits",query);
    b.add("visits",use);
    b.add("visits",sphinx);
    b.priority("visits",onAdventureEnter,-500);
    b.priority("visits",onAdventureEnd,-500);
    b.priority("visits",onAdventureQuery,-1000);
    b.priority("visits",onAdventureUse,-1000);
    b.priority("visits",onVisit,-1000);

    b.add("relics",relic);
    b.add("relics",gifts);
    b.priority("relics",onTurn,3500);
    b.add("weekly_prayer",calendar);
    b.add("weekly_prayer",prayer);
    b.priority("weekly_prayer",onTurn,4900);
    b.priority("weekly_prayer",onTurnActor,4900);

    b.add("combat",auras);
    b.add("combat",opening);
    b.add("combat",results);
    b.add("combat",captions);
    b.add("combat",hint);
    b.priority("combat",onScenario,1000);
    b.priority("combat",onBattlePrepare,500);
    b.priority("combat",onBattleResult,500);
    b.priority("combat",onSpellDefinition,-500);
    b.priority("combat",onScreenHint,-500);
}
}
