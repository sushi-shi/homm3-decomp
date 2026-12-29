#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "artifact.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "inputmgr.h"
#include "message.h"
#include "army.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "expansion.h"
#include "resourcemanager.h"
#include "textresource.h"
#include "era.h"
#include "era_conversion.h"
#include "era_neutral.h"
#include "era_charter.h"
#include "era_ranks.h"
#include "era_editor.h"
#include "era_creatures.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool g_enabled;
static TrainingPolicy s_rates;
static bool g_halfSeventh;
static bool g_basic;
static TSpreadsheetResource* g_sheet;

void configureRanks(bool halfSeventh, bool basic)
{
    resetRanks();
    delete g_sheet;
    g_enabled = handles(onBattleExperience);
    TrainingRates e={gpGame ? gpGame->sSetup.difficulty : 0};
    TrainingRatesResult rates={{100,10,50,100}};
    if (g_enabled && handles(onTrainingRates))
        emit(e,rates);
    s_rates=rates.rates;
    g_sheet = g_enabled || handles(onGuardForce) ? ResourceManager::ExpansionSheet("crexpbon.txt") : NULL;
    g_halfSeventh = halfSeventh;
    g_basic = basic;
}

// Slot identities use the owning hero or town. Scratch groups and monsters
// have no persistence. Never store game pointers in a save.
static int firstSlot(const armyGroup& group)
{
    if (!gpGame)
        return -1;
    int i;
    for (i = 0; i < kNumHeroes; ++i)
        if (&gpGame->heroPool[i].heroArmy == &group)
            return i * 7;
    for (i = 0; i < gpGame->townPool.size(); ++i)
        if (&gpGame->townPool[i].get_army() == &group)
            return (kNumHeroes + i) * 7;
    return -1;
}

struct Formation {
    int type, count, xp, standard, banners;
};

static Formation formation(int key, int type, int count)
{
    Formation f = {type, count, 0, 0};
    if (key < 0 || !unitAvailable(type) || count <= 0)
        return f;
    int initial = read(StackCount, key);
    TCreatureType old = TCreatureType(read(StackType, key) - 1);
    if (!unitAvailable(old) || initial <= 0)
        return f;
    int xp = read(StackXP, key);
    if (xp < 0 || xp > 1000000)
        return f;
    if (type != old) {
        if (UpgradedCreatureType(old) != type)
            return f;
        xp = xp * 3 / 4;
    }
    f.xp = count <= initial ? xp : int((__int64)xp * initial / count);
    int banner = read(StackBanner, key);
    f.standard = banner >= 1 && banner <= 9 ? banner : 0;
    int countBanners = read(BannerCount, key);
    if (f.standard)
        f.banners = countBanners > 0 && countBanners <= 1000000 ? countBanners : 1;
    return f;
}

static void save(int key, const Formation& f)
{
    if (key < 0)
        return;
    bool keep = f.count > 0 && unitAvailable(f.type) && (f.standard || f.xp);
    store(StackType, key, keep ? f.type + 1 : 0);
    store(StackCount, key, keep ? f.count : 0);
    store(StackXP, key, keep ? f.xp : 0);
    store(StackBanner, key, keep ? f.standard : 0);
    store(BannerCount, key, keep ? f.banners : 0);
}

void clearRank(armyGroup& group, int slot)
{
    if (!g_enabled)
        return;
    int first = firstSlot(group);
    Formation empty = {0};
    if (first >= 0)
        save(first + slot, empty);
}

void syncRanks(armyGroup& group)
{
    if (!g_enabled)
        return;
    int first = firstSlot(group);
    if (first >= 0)
        for (int i = 0; i < 7; ++i)
            save(first+i, formation(first+i, group.armies[i], group.numTroops[i]));
}

void swapRanks(armyGroup& src, int from, armyGroup& dest, int to)
{
    if (!g_enabled)
        return;
    int a = firstSlot(src), b = firstSlot(dest);
    if (a < 0 && b < 0)
        return;
    if (a >= 0) a += from;
    if (b >= 0) b += to;
    Formation source = formation(a, src.armies[from], src.numTroops[from]);
    Formation target = formation(b, dest.armies[to], dest.numTroops[to]);
    save(a, target);
    save(b, source);
}

static void transfer(Formation& src, Formation& dest, int count)
{
    if (count < 1 || count > src.count || dest.count < 0 || count > INT_MAX - dest.count)
        return;
    dest.type = src.type;
    dest.xp = int(((__int64)src.xp * count + (__int64)dest.xp * dest.count) / (count + dest.count));
    dest.count += count;
    src.count -= count;
    if (!src.count) {
        if (!dest.standard)
            dest.standard = src.standard;
        dest.banners += src.banners;
    }
}

// Merge works on copies and may still fail when both armies have seven
// distinct creatures. Carry the original slot masks until it succeeds.
RankMerge::RankMerge()
{
    for (int i = 0; i < 7; ++i)
        m_sources[i] = 1 << i;
}

void RankMerge::absorb(int slot, int source)
{
    m_sources[slot] |= 1 << (source + 7);
}

void RankMerge::combine(int slot, int other)
{
    m_sources[slot] |= m_sources[other];
    m_sources[other] = 0;
}

void RankMerge::commit(armyGroup& target, armyGroup& source)
{
    if (!g_enabled)
        return;
    int a = firstSlot(target), b = firstSlot(source);
    if (a < 0 && b < 0)
        return;
    Formation original[14];
    int i;
    for (i = 0; i < 7; ++i) {
        original[i] = formation(a < 0 ? -1 : a+i, target.armies[i], target.numTroops[i]);
        original[i+7] = formation(b < 0 ? -1 : b+i, source.armies[i], source.numTroops[i]);
    }
    Formation empty = {0};
    for (i = 0; i < 7; ++i) {
        Formation combined = empty;
        for (int n = 0; n < 14; ++n)
            if ((m_sources[i] & (1 << n)) && original[n].count > 0)
                transfer(original[n], combined, original[n].count);
        if (a >= 0) save(a+i, combined);
        if (b >= 0) save(b+i, empty);
    }
}

void addRanks(armyGroup& target, armyGroup& source, int index)
{
    if (!g_enabled)
        return;
    int empty = -1;
    for (int i = 0; i < 7; ++i) {
        if (target.armies[i] == source.armies[index]) {
            splitRanks(source, index, target, i, target.numTroops[i]+source.numTroops[index]);
            return;
        }
        if (target.armies[i] == eCreatureNone && empty < 0)
            empty = i;
    }
    if (empty >= 0)
        splitRanks(source, index, target, empty, source.numTroops[index]);
}

void splitRanks(armyGroup& src, int from, armyGroup& dest, int to, int newSize)
{
    if (!g_enabled || (&src == &dest && from == to))
        return;
    int a = firstSlot(src), b = firstSlot(dest);
    if (a < 0 && b < 0)
        return;
    if (a >= 0) a += from;
    if (b >= 0) b += to;
    Formation source = formation(a, src.armies[from], src.numTroops[from]);
    Formation target = formation(b, dest.armies[to], dest.numTroops[to]);
    if (newSize > target.count)
        transfer(source, target, newSize - target.count);
    else
        transfer(target, source, target.count - newSize);
    save(a, source);
    save(b, target);
}

static BattleExperienceResult award(Formation& f, int troops, int defeated, bool human)
{
    const TCreatureTypeTraits& t = akCreatureTypeTraits[f.type];
    int threshold = akCreatureTypeTraits[eCreatureBloodDragon].baseFightValue;
    int tier = t.level >= 0 && t.level < 7 ? t.level + 1 : 7;
    BattleExperience e = { f.type, tier, troops, defeated, human, gpGame->sSetup.difficulty,
        threshold > 0 && t.baseFightValue >= threshold, g_halfSeventh, f.xp, f.standard - 1 };
    BattleExperienceResult r = { f.xp };
    if (emit(e, r))
        f.xp = r.experience;
    return r;
}

static int slotKey(const armyGroup& group, int slot)
{
    if (!g_enabled || slot < 0 || slot >= 7 || group.numTroops[slot] < 1 || !unitAvailable(group.armies[slot]))
        return -1;
    int first = firstSlot(group);
    return first < 0 ? -1 : first + slot;
}

void grantTraining(armyGroup& group,int value,bool human)
{
    if (value<=0)
        return;
    for (int i=0; i<7; ++i) {
        int key=slotKey(group,i);
        if (key<0)
            continue;
        Formation f=formation(key,group.armies[i],group.numTroops[i]);
        int cap=award(f,f.count,0,human).maximum;
        int gain=value;
        if (human && f.standard==6 && gain<INT_MAX/2)
            gain+=gain/2;
        if (cap>f.xp)
            f.xp+=gain>cap-f.xp ? cap-f.xp : gain;
        save(key,f);
    }
}

void heroTraining(hero* who,int gain)
{
    if (!g_enabled || !handles(onExperienceRate) || gain<=0 ||
        unsigned(who->playerOwner)>=8 || !who->belongs_to_human())
        return;
    ExperienceRate e={gain,false,true};
    e.rates=s_rates;
    ExperienceRateResult r={0};
    if (emit(e,r))
        grantTraining(who->heroArmy,r.value,true);
}

void rememberTraining(int owner)
{
    if (!g_enabled || !handles(onExperienceRate) || gpGame->IsHuman(owner))
        return;
    for (int i=0; i<kNumHeroes; ++i) {
        hero* h=gpGame->GetHero(THeroID(i));
        if (h->playerOwner==owner)
            store(TrainingBaseline,i,h->experience);
    }
}

void finishTraining(int owner)
{
    if (!g_enabled || !handles(onExperienceRate) || gpGame->IsHuman(owner))
        return;
    int sum=0;
    int i;
    for (i=0; i<kNumHeroes; ++i) {
        hero* h=gpGame->GetHero(THeroID(i));
        if (h->playerOwner!=owner)
            continue;
        int previous=read(TrainingBaseline,i);
        ExperienceRate e={h->experience>previous && previous>=0 ? h->experience-previous : 0,false};
        e.rates=s_rates;
        ExperienceRateResult r={0};
        store(TrainingBaseline,i,h->experience);
        if (emit(e,r) && r.value>0) {
            grantTraining(h->heroArmy,r.value);
            sum=r.value>INT_MAX-sum ? INT_MAX : sum+r.value;
        }
    }
    ExperienceRate e={sum,true};
    e.rates=s_rates;
    ExperienceRateResult r={0};
    if (emit(e,r) && r.value)
        for (i=0; i<gpGame->townPool.size(); ++i) {
            town& city=gpGame->townPool[i];
            if (city.playerOwner==owner && city.garrisonHero<0)
                grantTraining(city.get_army(),r.value);
        }
}

int veteran(armyGroup& group, int slot, int defeated, bool human)
{
    int key = slotKey(group, slot);
    if (key < 0)
        return 0;
    Formation f = formation(key, group.armies[slot], group.numTroops[slot]);
    award(f, f.count, defeated, human);
    save(key, f);
    return f.xp;
}

bool editTraining(hero* who,int slot,int value,bool ranks,bool assign)
{
    if (!g_enabled || !who)
        return false;
    bool changed=false;
    for (int i=0;i<7;++i) {
        if (slot>=0 && slot!=i)
            continue;
        int key=slotKey(who->heroArmy,i);
        if (key<0)
            continue;
        Formation f=formation(key,who->heroArmy.armies[i],who->heroArmy.numTroops[i]);
        BattleExperienceResult current=award(f,f.count,0,true);
        if (!current.maximum)
            continue;
        if (ranks) {
            int target=max(0,min(11,value+(assign ? 0 : current.rank)));
            // A rank is a range. Find the first experience giving that
            // rank under the active progression table.
            int low=0,high=current.maximum;
            while (low<high) {
                f.xp=(low+high)/2;
                int candidate=f.xp;
                if (award(f,f.count,0,true).rank>=target)
                    high=candidate;
                else
                    low=candidate+1;
            }
            f.xp=low;
        } else
            f.xp=max(0,min(current.maximum,value+(assign ? 0 : f.xp)));
        save(key,f);
        changed=true;
    }
    return changed;
}

int training(armyGroup& group, int slot, bool train, int& maximum)
{
    maximum = 0;
    int key = slotKey(group, slot);
    if (key < 0)
        return 0;
    Formation f = formation(key, group.armies[slot], group.numTroops[slot]);
    maximum = award(f, f.count, 0, true).maximum;
    if (train && maximum > 0) {
        f.xp = maximum;
        save(key, f);
    }
    return f.xp;
}

struct RankBonus {
    int hp, speed, attack, defense, low, high, shots, spells, responses;
    unsigned flags;
    RankEffectResult effect;
};

struct Training {
    army* stack;
    int key, rank;
    Formation f;
    RankBonus applied;
};
static Training g_training[2][8];

static Training* active(const army& stack)
{
    if (!g_enabled || !gpCombatManager)
        return NULL;
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < 8; ++i)
            if (g_training[side][i].stack == &stack && (i<7 || g_training[side][i].f.type == stack.armyType))
                return &g_training[side][i];
    return NULL;
}

static unsigned ability(char code)
{
    switch (code) {
    case 'F': return creatureFlyingArmy;
    case 'S': return creatureShootingArmy;
    case 'B': return creatureHasExtendedAttack;
    case 'L': return creatureAlive;
    case 'P': return creatureImmuneToMindSpells;
    case 'E': return creatureNoMeleePenalty;
    case 'I': return creatureImmuneToFireSpells;
    case 'D': return creatureTwoAttacks;
    case 'R': return creatureFreeAttack;
    case 'M': return creatureNoMorale;
    case 'U': return creatureUndead;
    case 'A': return creatureMultiHeaded;
    case 'G': return creatureDragon;
    }
    return 0;
}

// For the core rank bonuses there is one default per tier and an
// optional replacement per creature. Other records describe abilities.
static RankBonus bonuses(const Training& t, int rank)
{
    const TCreatureTypeTraits& c = akCreatureTypeTraits[t.f.type];
    int level = c.level >= 0 && c.level < 7 ? c.level : 6;
    int column = rank < 10 ? rank : 10;
    RankBonus b = {0};
    int hpPercent = 5 * column;
    if (g_sheet) {
        for (int i = 1; i < g_sheet->GetNumberOfRows(); ++i) {
            if (g_sheet->GetNumberOfColumns(i) < 14)
                continue;
            const TSpreadsheetResource::TStringVector& row = g_sheet->GetRow(i);
            int type = atoi(row[0]);
            if (type != -8 && type != -level-1 && type != t.f.type)
                continue;
            int value = atoi(row[3 + column]);
            if (value < 0 || value > 255)
                continue;
            char op = *row[2];
            if (meleeOnly(t.f.type) && (*row[1]=='O' ||
                (*row[1]=='f' && (op=='S' || op=='E' || op=='s'))))
                continue;
            switch (*row[1]) {
            case 'A': b.attack = op == '=' ? value - c.attackSkill : value; break;
            case 'D': b.defense = op == '=' ? value - c.defenseSkill : value; break;
            case 'H':
                hpPercent = op == '%' ? value : 0;
                b.hp = op == '%' ? 0 : value;
                break;
            case 'M': b.high = op == '=' ? value - c.damageHighBound : value; break;
            case 'm': b.low = op == '=' ? value - c.damageLowBound : value; break;
            case 'S': b.speed = value; break;
            case 'O': if (!g_basic) b.shots = value; break;
            case 'P': if (!g_basic) b.spells = value; break;
            case 'R': if (!g_basic) b.responses = value; break;
            case 'f': if (!g_basic && value == 1) b.flags |= ability(op); break;
            }
        }
    } else {
        // The unexpanded game has no creature-specific rank table.
        static const int maxima[7][4] = {
            {3,3,2,2}, {4,4,4,3}, {5,5,5,5}, {8,8,5,4},
            {8,8,7,7}, {9,9,9,8}, {10,10,10,10}
        };
        b.attack = column * maxima[level][0] / 10;
        b.defense = column * maxima[level][1] / 10;
        b.high = column * maxima[level][2] / 10;
        b.low = column * maxima[level][3] / 10;
    }
    switch (t.f.standard - 1) {
    case 0: hpPercent *= 2; b.hp = 2*b.hp + 2; break;
    case 1: b.attack = 2*b.attack + 2; break;
    case 2: b.defense = 2*b.defense + 2; break;
    case 3: b.low = 2*b.low + 1; b.high = 2*b.high + 1; break;
    case 4: b.speed = 2*b.speed + 1; break;
    case 8: b.responses += 2; break;
    }
    if (!g_basic && handles(onRankEffect)) {
        RankEffect e={t.f.type,column};
        if (emit(e,b.effect) && b.effect.melee)
            b.flags|=creatureNoMeleePenalty;
    }
    b.hp += c.hitPoints * hpPercent / 100;
    return b;
}

static void applyRank(Training& t, int rank)
{
    RankBonus b = bonuses(t, rank);
    const RankBonus& old = t.applied;
    army& stack = *t.stack;
    TCreatureTypeTraits& c = stack.sMonInfo;
    c.hitPoints += b.hp - old.hp;
    stack.origHitPoints += b.hp - old.hp;
    c.speed += b.speed - old.speed;
    stack.origSpeed += b.speed - old.speed;
    c.attackSkill += b.attack - old.attack;
    c.defenseSkill += b.defense - old.defense;
    c.damageLowBound += b.low - old.low;
    c.damageHighBound += b.high - old.high;
    c.numShots += b.shots - old.shots;
    c.m_numSpells += b.spells - old.spells;
    stack.retaliationCount += b.responses - old.responses;
    c.attributes |= b.flags;
    t.applied = b;
    t.rank = rank;
}

void rankSpell(army& attacker,bool after)
{
    const Training* t=active(attacker);
    if (!t || attacker.numTroops<1)
        return;
    const RankEffectResult& r=t->applied.effect;
    if (!r.cast || !r.chance || (r.after!=0)!=after || SRandom(1,100)>r.chance)
        return;
    combatManager& b=*gpCombatManager;
    SpellID spell=r.cast==1 ? eSpellSorrow : eSpellCurse;
    int side=attacker.get_owning_side();
    if (unsigned(side)>=2)
        return;
    for (int i=0; i<b.numArmies[1-side]; ++i) {
        army& target=b.Armies[1-side][i];
        if (target.numTroops && target.IsActive() && b.ValidSpellTargetArmy(
                spell,side,&target,false,combatManager::eCasterCreature))
            target.SetSpellInfluence(spell,2,eMasteryExpert,NULL);
    }
}

int currentRank(const army& stack)
{
    Training* t = active(stack);
    return t ? t->rank : 0;
}

void adaptRank(army& stack)
{
    Training* t = active(stack);
    if (!t)
        return;
    memset(&t->applied,0,sizeof(t->applied));
    int prior = t->f.type;
    t->f.type = stack.armyType;
    applyRank(*t,t->rank);
    t->f.type = prior;
}

int extraCounters(const army& stack)
{
    Training* t = active(stack);
    return t ? t->applied.responses : 0;
}

int bannerDamage(const army& stack, int damage, bool preview)
{
    Training* t = active(stack);
    if (!t || damage <= 0)
        return damage;
    if (t->f.standard == 7)
        return int((__int64)damage * 3 / 4);
    if (t->f.standard == 8 && !preview && SRandom(1, 100) <= 25)
        return damage / 2;
    return damage;
}

void resetRanks()
{
    memset(g_training, 0, sizeof(g_training));
}

void henchRank(army& stack,int experience,int banner)
{
    if (!g_enabled || unsigned(stack.group)>=2)
        return;
    Training& t = g_training[stack.group][7];
    t.stack = &stack;
    t.key = -1;
    t.f = formation(-1,stack.armyType,1);
    t.f.xp = experience;
    t.f.standard = banner+1;
    t.f.banners = banner>=0;
    memset(&t.applied,0,sizeof(t.applied));
    applyRank(t,award(t.f,1,0,true).rank);
}

bool releaseBanners(hero* who,int slot)
{
    int key = slotKey(who->heroArmy,slot);
    if (key < 0)
        return true;
    Formation f = formation(key,who->heroArmy.armies[slot],who->heroArmy.numTroops[slot]);
    if (f.banners > HERO_BACKPACK_CAPACITY-who->get_number_in_backpack(true))
        return false;
    while (f.banners-- > 0)
        if (!bannerSlot(who,slot,true))
            return false;
    return true;
}

void returnTraining(armyGroup& group,int slot,int experience)
{
    int key = slotKey(group,slot);
    if (key < 0 || !experience)
        return;
    Formation f = formation(key,group.armies[slot],group.numTroops[slot]);
    f.xp += experience/f.count;
    save(key,f);
}

void guardRank(army& actor,int rank)
{
    if (!unitAvailable(actor.armyType) || rank<=0)
        return;
    Training temporary={0};
    Training* prior=active(actor);
    if (prior && prior->rank>=rank)
        return;
    Training& t=prior ? *prior : temporary;
    if (!prior) {
        t.stack=&actor;
        t.key=-1;
        t.f=formation(-1,actor.armyType,actor.numTroops);
    }
    applyRank(t,rank);
}

void prepareRank(army& stack, armyGroup* group)
{
    if (!group)
        return;
    int key = slotKey(*group, stack.origPos);
    if (key < 0)
        return;
    Training& t = g_training[stack.group][stack.origPos];
    t.stack = &stack;
    t.key = key;
    t.f = formation(key, stack.armyType, stack.numTroops);
    memset(&t.applied, 0, sizeof(t.applied));
    applyRank(t, award(t.f, stack.numTroops, 0, true).rank);
}

int fightValue(int side)
{
    if (!g_enabled || !gpCombatManager || side < 0 || side > 1)
        return 0;
    __int64 value = 0;
    for (int i = 0; i < gpCombatManager->numArmies[side]; ++i) {
        const army& stack = gpCombatManager->Armies[side][i];
        if (stack.numTroops > 0 && stack.armyType >= 0 && !stack.Is(creatureClone))
            value += (__int64)stack.numTroops * akCreatureTypeTraits[stack.armyType].baseFightValue;
    }
    return value > INT_MAX ? INT_MAX : int(value);
}

static void reward(army* who, int before)
{
    if (!who || before <= 0 || who->numTroops < 1)
        return;
    Training* t = active(*who);
    if (!t || t->key < 0 || t->f.type != who->armyType)
        return;
    int delta = before - fightValue(1 - who->group);
    if (delta <= 0)
        return;
    bool human = gpCombatManager->IsHuman[who->group] != 0;
    BattleExperienceResult r = award(t->f, who->numTroops, delta, human);
    t->f.count = who->numTroops;
    save(t->key, t->f);
    if (r.rank > t->rank) {
        applyRank(*t, r.rank);
        if (!gpCombatManager->IsQuickCombat() && gpCombatManager->mainWindow) {
            sprintf(gText, "%s have reached rank %d.", who->GetName(), r.rank);
            gpCombatManager->mainWindow->combat_message(gText, true, false);
        }
    }
}

void rewardAction(army* attacker, int before, army* defender, int returned)
{
    if (g_enabled) {
        reward(attacker, before);
        if (defender && defender->group != attacker->group)
            reward(defender, returned);
    }
}

bool bannerSlot(hero* who, int slot, bool remove)
{
    if (!who)
        return false;
    int key = slotKey(who->heroArmy, slot);
    if (key < 0)
        return false;
    Formation f = formation(key, who->heroArmy.armies[slot], who->heroArmy.numTroops[slot]);
    if (remove) {
        if (!f.standard || !who->add_to_backpack(type_artifact(eArtifactWarlordsBanner), -1))
            return false;
        if (--f.banners == 0)
            f.standard = 0;
    } else {
        if (f.standard)
            return false;
        for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i)
            if (who->get_backpack(i).type == eArtifactWarlordsBanner) {
                who->remove_backpack_artifact(short(i));
                f.standard = 1;
                f.banners = 1;
                break;
            }
        if (!f.standard)
            return false;
    }
    save(key, f);
    return true;
}

bool bannerOrders(hero* who, int action)
{
    if (!g_enabled || !who || !handles(onBannerOrders) || action < 0 || action > 10)
        return false;
    int base = firstSlot(who->heroArmy);
    if (base < 0)
        return false;
    BannerOrders e = { action };
    BannerOrdersResult r = {{0}};
    int i, count = 0;
    syncRanks(who->heroArmy);
    for (i = 0; i < 7; ++i) {
        e.equipped[i] = read(StackBanner, base+i) - 1;
        if (e.equipped[i] >= 0)
            ++count;
        e.saved[i] = read(BannerOrdersSaved, base+i);
    }
    if (!count || !emit(e, r))
        return false;
    for (i = 0; i < 7; ++i) {
        if (r.remember)
            store(BannerOrdersSaved, base+i, e.equipped[i] < 0 ? 0 : e.equipped[i]);
        if (e.equipped[i] >= 0 && r.options[i] >= 0)
            store(StackBanner, base+i, r.options[i]+1);
    }
    return true;
}

bool rankControl(hero* who, int slot, bool right)
{
    if (!g_enabled || !who || who->playerOwner < 0 ||
            who->playerOwner != gpGame->GetLocalPlayerGamePos() ||
            !(gpInputManager->GetCurrQuals() & MESSAGE_MODIFIER_CONTROL_KEYS))
        return false;
    if (slot < 0) {
        if (!handles(onBannerOrders))
            return false;
        const char* labels[] = {"Health", "Attack", "Defense", "Damage", "Speed", "Experience", "More..."};
        const char* more[] = {"Reduce damage", "Block damage", "Retaliation", "Store orders", "Recall orders"};
        int action = choose("Set all Warlord's Banners", labels, 7);
        if (action == 6) {
            action = choose("Set all Warlord's Banners", more, 5);
            if (action != -1) action += 6;
        }
        if (action >= 0 && !bannerOrders(who, action))
            NormalDialog("No banners are equipped.", NORMAL_DIALOG_DEFAULT, -1, -1,
                         -1, 0, -1, 0, -1, 0, -1, 0);
        return true;
    }
    int key = slotKey(who->heroArmy, slot);
    if (key < 0)
        return false;
    if (bannerSlot(who, slot, right))
        return true;
    Formation f = formation(key, who->heroArmy.armies[slot], who->heroArmy.numTroops[slot]);
    BattleExperienceResult r = award(f, f.count, 0, true);
    sprintf(gText, "{%s}\n\nRank %d\nExperience %d / %d\nNext threshold %d",
            GetArmyName(TCreatureType(f.type), f.count), r.rank, r.experience, r.maximum, r.nextRank);
    NormalDialog(gText, right ? NORMAL_DIALOG_POPUP : NORMAL_DIALOG_DEFAULT, -1, -1,
                 -1, 0, -1, 0, -1, 0, -1, 0);
    return true;
}

} // namespace Era
