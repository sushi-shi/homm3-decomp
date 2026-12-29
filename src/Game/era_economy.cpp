#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "herospec.h"
#include "town.h"
#include "creaturetype.h"
#include "mapcell.h"
#include "advmgr.h"
#include "text.h"
#include "kb.h"
#include "winmgr.h"
#include "misc.h"
#include "era.h"
#include "era_changes.h"
#include "era_skills.h"
#include "module_memory.h"
#include "era_ranks.h"
#include "era_factions.h"
#include "era_town.h"
#include "era_cells.h"
#include "era_dialog.h"
#include "era_calendar.h"
#include "era_mithril.h"
#include "era_charter.h"
#include "soundmgr.h"
#include "era_sites.h"
#include "era_creatures.h"
#include "era_language.h"
#include "era_window.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {
int investment(const town& site, int tier)
{
    if (!handles(onTownProject) || unsigned(tier + 1) > 7 || unsigned(site.id) >= playerData::TOWN_SLOT_COUNT)
        return 0;
    return read(TownInvestment, site.id * 8 + tier + 1);
}

static bool readProject(const town& site, int step, int slot, TownProject& e)
{
    if (unsigned(site.id) >= playerData::TOWN_SLOT_COUNT || unsigned(site.townType) >= kNumTownTypes ||
        !snapshotWallet(e.wallet, site.playerOwner))
        return false;
    e.step = step;
    e.slot = slot;
    e.day = gpGame->get_current_turn();
    e.town = site.id;
    e.faction = site.townType;
    e.locked = read(ExpansionDate, site.id) == e.day;
    e.hall = site.HasBuilding(HALL_CITY_ID, false) || site.HasBuilding(HALL_CAPITOL_ID, false);
    e.reserve = investment(site, -1);
    e.computer = !gpGame->IsHuman(site.playerOwner);
    e.sale = charterSale() && gpGame->day == 7;
    e.mithril = mithrilEnhancements();
    for (int i = 0; i < 7; ++i) {
        ProjectTier& tier = e.tiers[i];
        tier.unit = gDwellingType[site.townType][i + 7];
        if (!unitAvailable(tier.unit)) {
            tier.unit = -1;
            continue;
        }
        tier.built = site.HasBuilding(DWELLING_0_UPG_ID + i, true);
        tier.issued = investment(site, i);
        const TCreatureTypeTraits& type = akCreatureTypeTraits[tier.unit];
        tier.growth = type.growthRate;
        tier.weekBonus = weekGrowth(tier.unit);
        for (int j = 0; j < NUM_RESOURCES; ++j)
            tier.price[j] = type.cost[j];
    }
    return true;
}

static bool sameProject(const MemoryActor& actor, const Listener& listener, const TownProject& e)
{
    if (!actor.current() || !activeListener(listener) ||
        (e.step != ProjectStepDaily && e.wallet.player != gpGame->GetLocalPlayerGamePos()))
        return false;
    TownProject now = {0};
    if (!readProject(gpGame->townPool[e.town], e.step, e.slot, now))
        return false;
    memcpy(now.memory, e.memory, sizeof(e.memory));
    return !memcmp(&now, &e, sizeof(e));
}

static void picture(std::vector<type_dialog_resource>& pictures, int kind, int number)
{
    type_dialog_resource one;
    one.resource=EGameResource(kind);
    one.qualifier=number;
    pictures.push_back(one);
}

static bool confirmProject(const TownProject& e, const TownProjectResult& r)
{
    std::vector<type_dialog_resource> pictures;
    if (r.increase) {
        const bool hall = e.step == ProjectStepHall;
        if (!hall)
            picture(pictures, RES_MONSTER, e.tiers[e.slot].unit);
        // Lines 321–332 and 442–453 also use Resource.def for Mithril.
        static const int dwelling[] = {WOOD, ORE, GOLD, MERCURY, SULFUR, CRYSTAL, GEMS, 7};
        static const int reserve[] = {GOLD, MERCURY, SULFUR, CRYSTAL, GEMS, 7, WOOD, ORE};
        for (int i = 0; i <= NUM_RESOURCES; ++i) {
            const int kind = hall ? reserve[i] : dwelling[i];
            if (r.cost[kind])
                picture(pictures, RES_SMALL_RESOURCE + kind, r.cost[kind]);
        }
    }
    return r.message[0] && showPictures(r.message, pictures, r.action == ProjectActionBuy, EightPictures);
}

static int chooseProject(const TownProject& e, const TownProjectResult& r)
{
    Box box;
    beginBox(box, BoxChooseOrCancel, r.message);
    box.zeros = true;
    int slots[7], count = 0;
    for (int i = 0; i < 7; ++i) {
        const ProjectTier& tier = e.tiers[i];
        if (tier.built) {
            boxPicture(box, RES_MONSTER, tier.unit | (tier.issued << 16));
            slots[count++] = i;
        }
    }
    const int selected = count ? showBox(box) - 1 : -1;
    return selected >= 0 && selected < count ? slots[selected] : -1;
}

// Daily grants have no payer. A human purchase is tied to the tier,
// price, owner, saved improvement and day shown at confirmation.
static bool commitProject(const Listener& listener, const MemoryActor& actor, const TownProject& e,
                          const TownProjectResult& r)
{
    const bool daily = e.step == ProjectStepDaily;
    const bool lockOnly = r.action == ProjectActionLock;
    const int issued = r.slot < 0 ? e.reserve : e.tiers[r.slot].issued;
    const int limit = r.slot < 0 ? 1000000 : 16000;
    const bool built = r.slot < 0 ? e.hall : e.tiers[r.slot].built != 0;
    bool valid = !e.locked;
    if (daily)
        valid = valid && e.day > 1 && e.computer && (lockOnly || r.action == ProjectActionGrant);
    else
        valid = valid && r.action == ProjectActionBuy && e.step != ProjectStepMenu &&
                r.slot == (e.step == ProjectStepHall ? -1 : e.slot);
    if (lockOnly)
        valid = valid && !r.increase;
    else
        valid = valid && built && r.increase > 0 && r.increase <= limit - issued;
    ResourceDelta payment = {0};
    for (int i = 0; i <= NUM_RESOURCES; ++i) {
        if (daily && r.cost[i])
            valid = false;
        payment.change[i] = -r.cost[i];
    }
    if (!valid || !canAdjust(e.wallet, payment)) {
        rejectRequest(listener, "town expansion requires an available project and sufficient stock");
        return false;
    }
    PendingMemory pending;
    const int rows = walletRows(e.wallet, payment) + int(!read(ExpansionDate, e.town)) +
                     int(!lockOnly && !issued);
    if (!prepareMemory(listener, actor, e.memory, r.memory, pending, rows))
        return false;
    applyChange(e.wallet, payment);
    if (!lockOnly)
        store(TownInvestment, e.town * 8 + r.slot + 1, issued + r.increase);
    store(ExpansionDate, e.town, e.day);
    commitMemory(pending);
    if (!daily && gpSoundManager)
        launch_sample("buildtwn.82M");
    return true;
}

static bool offerProject(town& site, int step)
{
    Listener listener;
    if (!firstListener(onTownProject, listener))
        return false;
    const MemoryActor actor = MemoryActor::forTown(site.id, site.playerOwner);
    TownProject e = {0};
    if (!actor.current() || &site != &gpGame->townPool[site.id] || !readProject(site, step, 0, e))
        return false;
    do {
        TownProjectResult r = {0};
        if (!readMemory(listener, actor, e.memory) || !emitOne(listener, e, r) || r.action == ProjectActionPass)
            continue;
        if (step == ProjectStepDaily)
            return commitProject(listener, actor, e, r);
        if (step == ProjectStepMenu && r.action == ProjectActionChoose) {
            const int selected = chooseProject(e, r);
            if (selected < 0 || !sameProject(actor, listener, e))
                return false;
            e.step = ProjectStepDwelling;
            e.slot = selected;
            memset(&r, 0, sizeof(r));
            if (!emitOne(listener, e, r))
                return false;
        }
        if (r.action != ProjectActionNotice && r.action != ProjectActionBuy) {
            rejectRequest(listener, "town project requires a quote or a notice");
            return false;
        }
        if (!confirmProject(e, r) || !sameProject(actor, listener, e))
            return false;
        return commitProject(listener, actor, e, r);
    } while (nextListener(listener));
    return false;
}

bool expansionMenu(town& site, bool hall)
{
    if (site.playerOwner < 0 || site.playerOwner != gpGame->GetLocalPlayerGamePos())
        return false;
    return offerProject(site, hall ? ProjectStepHall : ProjectStepMenu);
}

bool townRemark(char* buffer, int capacity, TownRemark kind, int owner, int number)
{
    if (!handles(onTownNote))
        return false;
    TownNote e = {kind, number, owner};
    TownNoteResult r = {{0}};
    if (!emit(e, r) || !r.message[0] || int(strlen(r.message)) >= capacity)
        return false;
    strcpy(buffer, r.message);
    return true;
}

// PerDay precedes calculate_production and can run without an active
// player. Visit the map's towns in object order, including covered ones.
void dailyTownProjects()
{
    if (!handles(onTownProject))
        return;
    type_point at(-1, 0, 0);
    NewmapCell* cell;
    while ((cell = nextObject(TOWN, -1, at)) != NULL) {
        const unsigned id = cell->get_map_extraInfo();
        if (id < gpGame->townPool.size())
            offerProject(gpGame->townPool[id], ProjectStepDaily);
    }
}

static int hall(const town& site)
{
    if (site.HasBuilding(HALL_CAPITOL_ID, false)) return 4;
    if (site.HasBuilding(HALL_CITY_ID, false)) return 3;
    return site.HasBuilding(HALL_TOWN_ID, false) ? 2 : 1;
}

static int workersIncome(const town& site)
{
    return haveWorkers() ? read(Peons, site.id) : 0;
}

static bool specializes(const hero* who)
{
    const THeroSpecificAbility& a = akHeroSpecificAbilities[who->id];
    return a.m_type == eHeroAbilitySecondarySkill && a.m_skill == eSecSkillEstates;
}

static void addEstates(TownIncome& e, int heroId, int focus)
{
    if (unsigned(heroId) >= kNumHeroes)
        return;
    const hero* who = gpGame->GetHero(THeroID(heroId));
    const int rank = who->SSLevel[eSecSkillEstates] + specializes(who);
    e.estates += rank;
    if (heroId == focus)
        e.focused += rank;
}

// Each town rounds separately. The income query reports the selected
// hero's contribution to that same payment, including employed troops.
static TownIncomeResult calculateIncome(const town& site, int base, int focus)
{
    TownIncomeResult r = {base};
    if (!handles(onTownIncome))
        return r;
    TownIncome e = {hall(site), site.HasBuilding(HOLY_GRAIL_ID, true),
                    workersIncome(site), 0, base, investment(site, -1)};
    if (unsigned(site.playerOwner) < kNumPlayers && townEstates()) {
        const playerData& p = gpGame->player[site.playerOwner];
        int i;
        for (i = 0; i < p.numHeroes; ++i)
            addEstates(e, p.heroes[i], focus);
        for (i = 0; i < p.numTowns; ++i)
            addEstates(e, gpGame->GetTown(p.towns[i])->garrisonHero, focus);
    }
    if (!emit(e, r)) {
        r.total = base;
        r.contribution = 0;
    }
    return r;
}

int townIncome(const town& site, int base)
{
    return calculateIncome(site, base, -1).total;
}

int estatesBonus(const hero& who)
{
    if (!townEstates() || unsigned(who.playerOwner) >= kNumPlayers)
        return 0;
    const playerData& p = gpGame->player[who.playerOwner];
    __int64 total = 0;
    for (int i = 0; i < p.numTowns; ++i) {
        const town& site = *gpGame->GetTown(p.towns[i]);
        total += calculateIncome(site, site.baseGoldIncome(), who.id).contribution;
    }
    return total > INT_MAX ? INT_MAX : int(total);
}

static bool readWorkers(WorkerArmy& army, int id, const armyGroup& group, int owner)
{
    if (id >= 0 && (id >= kNumHeroes || gpGame->GetHero(THeroID(id))->playerOwner != owner))
        return false;
    army.hero = id;
    if (!snapshotArmy(army.slots, group))
        return false;
    for (int i = 0; i < armyGroup::ARMY_GROUP_SLOT_COUNT; ++i) {
        const int unit = army.slots[i].unit;
        if (unit < 0)
            continue;
        const TCreatureTypeTraits& type = akCreatureTypeTraits[unit];
        army.fight[i] = type.baseFightValue;
        strncpy(army.names[i], type.m_plural_name, sizeof(army.names[i]) - 1);
    }
    return true;
}

static bool workforce(town& site, Workforce& e)
{
    e.town = site.id;
    e.owner = site.playerOwner;
    e.current = workersIncome(site);
    if (!readWorkers(e.defenders, site.garrisonHero, site.defenders(), e.owner))
        return false;
    e.visitor.hero = -1;
    const int guest = site.occupyingHero;
    if (unsigned(guest) < kNumHeroes) {
        const hero& who = *gpGame->GetHero(THeroID(guest));
        if (who.playerOwner == e.owner && !readWorkers(e.visitor, guest, who.heroArmy, e.owner))
            return false;
    }
    return true;
}

// The original checkbox numbers identify slots, including gaps. Snapshot
// both armies again to bind the order to the same hero, stack generations,
// ranks, and banners. Nothing is dismissed if any part has changed.
static bool employ(const Listener& listener, const MemoryActor& actor, const Workforce& e,
                   const WorkforceResult& r, const BoxResult& marked)
{
    if (!actor.current() || !activeListener(listener) || giCurPlayer != e.owner)
        return false;
    town& live = gpGame->townPool[e.town];
    Workforce now = {0};
    if (!workforce(live, now) || now.current != e.current ||
        memcmp(&now.defenders, &e.defenders, sizeof(now.defenders)) ||
        memcmp(&now.visitor, &e.visitor, sizeof(now.visitor)))
        return false;
    const bool visitor = r.source == WorkerSourceVisitor;
    const WorkerArmy& army = visitor ? e.visitor : e.defenders;
    bool selected = false, stays = false;
    int total = e.current;
    int slot;
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot) {
        if (!marked.marks[slot]) {
            if (army.slots[slot].count > 0)
                stays = true;
            continue;
        }
        const WorkOffer& offer = r.offers[slot];
        if (!offer.label[0] || army.slots[slot].count <= 0 || offer.wage > INT_MAX - total)
            return false;
        selected = true;
        total += offer.wage;
    }
    if (!selected)
        return false;
    if (!stays && army.hero >= 0) {
        const char* text = findModText("es.785.keepTroops");
        NormalDialog(text ? text : "A hero must keep at least one stack.", NORMAL_DIALOG_DEFAULT);
        return false;
    }
    PendingMemory pending;
    if (!prepareMemory(listener, actor, e.memory, r.memory, pending, int(!e.current && total)))
        return false;
    armyGroup& group = visitor ? gpGame->GetHero(THeroID(army.hero))->heroArmy : live.defenders();
    for (slot = 0; slot < armyGroup::ARMY_GROUP_SLOT_COUNT; ++slot)
        if (marked.marks[slot])
            removeStack(group, slot);
    store(Peons, e.town, total);
    commitMemory(pending);
    return true;
}

bool workers(town& site)
{
    Listener listener;
    if (site.playerOwner != giCurPlayer || !firstListener(onWorkforce, listener))
        return false;
    const MemoryActor actor = MemoryActor::forTown(site.id, site.playerOwner);
    Workforce e = {0};
    if (!actor.current() || &site != &gpGame->townPool[site.id] || !workforce(site, e))
        return false;
    do {
        WorkforceResult r = {0};
        if (!readMemory(listener, actor, e.memory) || !emitOne(listener, e, r) || r.source == WorkerSourcePass)
            continue;
        if (r.source == WorkerSourceEmpty) {
            if (r.title[0])
                NormalDialog(r.title, NORMAL_DIALOG_DEFAULT);
            return false;
        }
        const bool visitor = r.source == WorkerSourceVisitor;
        if (visitor && (e.visitor.hero < 0 || site.defenders().HasCreatures())) {
            rejectRequest(listener, "a visitor may supply workers only in a town without defenders");
            continue;
        }
        Box box;
        beginBox(box, BoxCheck, r.title);
        box.count = armyGroup::ARMY_GROUP_SLOT_COUNT;
        for (int i = 0; i < box.count; ++i)
            strcpy(box.rows[i], r.offers[i].label);
        BoxResult marked;
        if (showBox(box, marked) <= 0)
            return false;
        return employ(listener, actor, e, r, marked);
    } while (nextListener(listener));
    return false;
}

void treasury(town& site, int newOwner, bool visible)
{
    const int former = site.playerOwner;
    if (newOwner == former)
        return;
    const bool gift = handover();
    const int givers = read(GivenTown, site.id);
    // Keep every giver through a series of handovers. Their protection
    // expires on the next real capture, even without the treasury rule.
    if (!gift && givers)
        store(GivenTown, site.id, 0);
    Listener listener;
    if (!firstListener(onTownClaim, listener))
        return;
    const MemoryActor actor = MemoryActor::forTown(site.id, former, true);
    if (!actor.current() || &site != &gpGame->townPool[site.id])
        return;
    TownClaim e = {0};
    e.town = site.id;
    strncpy(e.name, site.cName.c_str(), sizeof(e.name) - 1);
    e.hall = hall(site);
    e.former.player = e.incoming.player = -1;
    e.difficulty = gpGame->sSetup.difficulty;
    e.visible = visible;
    e.gift = gift;
    if (former >= 0) {
        if (!snapshotWallet(e.former, former))
            return;
        e.tyrant = read(TyrantPlayer, 0) == former + 1;
        const playerData& source = gpGame->player[former];
        for (int i = 0; i < source.numTowns; ++i) {
            const int id = source.towns[i];
            if (unsigned(id) >= gpGame->townPool.size() || gpGame->townPool[id].playerOwner != former)
                return;
            ++e.halls[hall(gpGame->townPool[id]) - 1];
        }
    }
    if (newOwner >= 0) {
        if (!snapshotWallet(e.incoming, newOwner))
            return;
        e.recapture = (givers & (1 << newOwner)) != 0;
        e.human = gpGame->IsHuman(newOwner);
        e.allied = former >= 0 && gpGame->OnSameTeam(former, newOwner);
    }
    do {
        TownClaimResult r = {{0}};
        if (!actor.current() || !readMemory(listener, actor, e.memory) || !emitOne(listener, e, r))
            continue;

        // A transfer can only debit the outgoing owner and credit the new one.
        // Each listener sees the balances left by its predecessors.
        bool transfer = false;
        for (int j = 0; j <= NUM_RESOURCES; ++j)
            transfer = transfer || r.transfer[j] != 0;
        ResourceDelta debit = {0}, credit = {0};
        if (transfer && !canTransfer(e.former, e.incoming, r.transfer, debit, credit)) {
            rejectRequest(listener, "invalid transfer between town owners");
            continue;
        }
        PendingMemory pending;
        const int rows = transfer ? walletRows(e.former, debit) + walletRows(e.incoming, credit) : 0;
        if (!prepareMemory(listener, actor, e.memory, r.memory, pending, rows))
            continue;
        if (transfer) {
            applyChange(e.former, debit);
            applyChange(e.incoming, credit);
        }
        commitMemory(pending);
        if (visible && e.human && r.message[0]) {
            std::vector<type_dialog_resource> pictures;
            for (int j = 0; j <= NUM_RESOURCES; ++j)
                if (r.transfer[j])
                    addPicture(pictures, j, r.transfer[j]);
            if (pictures.empty())
                NormalDialog(r.message, NORMAL_DIALOG_DEFAULT);
            else
                showPictures(r.message, pictures, false, EightPictures);
        }
        if (!actor.current() || !activeListener(listener) ||
            (former >= 0 && !snapshotWallet(e.former, former)) ||
            (newOwner >= 0 && !snapshotWallet(e.incoming, newOwner)))
            return;
    } while (nextListener(listener));
}

int mineLife(int width, bool underground)
{
    MineReserve e = { width, underground };
    MineReserveResult r = {0};
    if (!emit(e, r) || r.minimum <= 0 || r.maximum < r.minimum)
        return 0;
    // VRy1:Ry1 adds an inclusive draw starting from zero (755, line 21).
    return r.minimum + Random(0, r.maximum - r.minimum);
}

void initMines()
{
    if (!handles(onMineReserve) || gpGame->minePool.empty())
        return;
    type_point at(-1, 0, 0);
    for (int i = nextMine(at); i >= 0; i = nextMine(at))
        store(MineDays, i, mineLife(MAP_WIDTH, gpGame->GetNumMapLevels() > 1));
}

// A sign takes the entrance of a mine that has run dry.
//
//     . M M .        . M M .
//     . M M .   ->   . M M .
//     . . M @        . . S @       @ hero, S sign, can no longer be entered
static void closeMine(mine& source, const type_point& at)
{
    gpAdvManager->showPlace(at, 500);
    source.playerOwner = -1;
    NewmapCell* cell = gpGame->get_cell(at);
    Uncovered bare(cell);
    if (hasTemplate(SIGN, 0))
        gpGame->InsertObject(at.x, at.y, at.z, SIGN, 0, 0);
    // UN:I uses a sign for the drawing and OBJ_BLANK_1 for the object.
    // TR:E1 P0 clears the entrance and sets the blocked bit.
    cell->type = TAdventureObjectType(1);
    cell->objectIndex = 0;
    cell->is_trigger = false;
    cell->IsBlocked = true;
    cell->Passable = false;
}

bool depleted(int index)
{
    return handles(onMineReserve) && read(MineDays, index) < 0;
}

void drainMines()
{
    if (!handles(onMineReserve) || gpGame->minePool.empty())
        return;
    type_point at(-1, 0, 0);
    for (int i = nextMine(at); i >= 0; i = nextMine(at)) {
        mine& source = gpGame->minePool[i];
        if (source.playerOwner < 0)
            continue;
        int left = read(MineDays, i);
        if (left > 1) {
            store(MineDays, i, left - 1);
        } else if (left == 1) {
            store(MineDays, i, -1);
            closeMine(source, at);
        }
    }
}

// Anybody may read the reserve of a mine that has an owner. It takes the
// place of the usual description.
bool mineHint(int index)
{
    if (!handles(onMineInfo) || index < 0 || index >= gpGame->minePool.size())
        return false;
    const mine& source = gpGame->minePool[index];
    MineInfo e = { source.type, read(MineDays, index) };
    if (unsigned(source.playerOwner) >= kNumPlayers || source.type < 0 || source.type >= NUM_RESOURCES)
        return false;
    MineInfoResult r = {0};
    if (!emit(e, r))
        return false;
    r.amount = mineYield(index,e.resource,r.amount);
    std::string text = std::string(gMineDescriptions[source.type]) + "\n    " + gOwnedByColor[source.playerOwner];
    NormalDialog(text.c_str(), NORMAL_DIALOG_POPUP, -1, -1, source.type, r.amount, -1, 0, -1, 0, -1, 0);
    return true;
}
}
