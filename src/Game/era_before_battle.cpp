#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "era.h"
#include "era_before_battle.h"
#include "era_rule_battle.h"
#include "era_battle_keys.h"
#include "era_commanders.h"
#include "era_difficulty.h"
#include "era_rewards.h"
#include "state.h"
#include "era_language.h"
#include "era_settings.h"
#include "era_options.h"
#include "era_repairs.h"
#include "era_rounds.h"
#include "module_memory.h"
#include "encounter.h"
#include "battle_turns.h"
#include "era_window.h"
#include "game.h"
#include "advmgr.h"
#include "global.h"
#include "hero.h"
#include "town.h"
#include "artifact.h"
#include "army.h"
#include "kb.h"
#include "spelldefs.h"
#include "winmgr.h"
#include "cmbtmgr.h"
#include "prefs.h"
#include "singleselectionwindow.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

// Listeners share their own two sides across combat phases. Registration
// order and event indices can differ, so use the module and runtime.
enum { BattleCellCount = 32 };
struct StackCell {
    int generation, value;
};
struct BattleRow {
    BattleRow* next;
    char module[65];
    unsigned generation, revision;
    int cells[2][BattleCellCount];
    StackCell marks[2][combatManager::MAX_COMBAT_ARMIES + 1];
    BattleStack actor, target;
};

static const BattleTurns s_beforePlacement = {-1, -1};
static unsigned s_attemptId;
BattleStorage* BattleStorage::s_active;

BattleStorage::BattleStorage()
    : m_outer(s_active), m_rows(NULL), m_turns(NULL), m_id(++s_attemptId)
{
    s_active = this;
}

// A computer simulation or an unopened encounter needs no turn state.
// Standalone previews keep their own state outside any active encounter.
BattleTurns& BattleStorage::turns()
{
    static BattleTurns standalone = s_beforePlacement;
    if (!s_active)
        return standalone;
    if (!s_active->m_turns)
        s_active->m_turns = new BattleTurns(s_beforePlacement);
    return *s_active->m_turns;
}

unsigned BattleStorage::serial()
{
    return s_active ? s_active->m_id : 0;
}

std::vector<RoundMark>& BattleStorage::marks()
{
    // Standalone previews have no encounter and cannot affect a live one.
    static std::vector<RoundMark> standalone;
    return s_active ? s_active->m_marks : standalone;
}

static RoundMark* roundMark(const Listener& who, const BattleStack& stack)
{
    std::vector<RoundMark>& list = BattleStorage::marks();
    for (size_t i = 0; i < list.size(); ++i)
        if (list[i].generation == stack.generation && list[i].profile == who.generation &&
            !strcmp(list[i].module, who.module))
            return &list[i];
    return NULL;
}

int BattleStorage::marked(const Listener& who, const BattleStack& stack)
{
    const RoundMark* current = roundMark(who, stack);
    return current ? current->flags : 0;
}

void BattleStorage::mark(const Listener& who, const BattleStack& stack, int flags)
{
    RoundMark* current = roundMark(who, stack);
    if (current)
        current->flags |= flags;
    else {
        RoundMark fresh = { stack.side, stack.slot, stack.generation, who.generation, flags };
        strcpy(fresh.module, who.module);
        marks().push_back(fresh);
    }
}

void BattleStorage::clear()
{
    m_marks.clear();
    while (m_rows) {
        BattleRow* row = m_rows;
        m_rows = row->next;
        delete row;
    }
}

BattleStorage::~BattleStorage()
{
    clear();
    delete m_turns;
    s_active = m_outer;
}

void BattleStorage::retry()
{
    clear();
    if (m_turns)
        *m_turns = s_beforePlacement;
    m_id = ++s_attemptId;
}

// The site may already have described its terrain to listeners before
// CombatMonsterEvent splits the guards and calls DoCombat.
void BattleStorage::takeOpening(BattleStorage& pending)
{
    if (m_outer == &pending)
        m_fields.swap(pending.m_fields);
    if (m_outer == &pending && !m_rows && pending.m_rows) {
        m_rows = pending.m_rows;
        pending.m_rows = NULL;
        pending.m_id = ++s_attemptId;
    }
}

// The map reward happens after DoCombat returns. Carry just the final
// attempt's cells back to the waiting encounter, never to a parent battle.
bool BattleStorage::deferRewards(BattleStorage& pending)
{
    if (s_active != this || m_outer != &pending || pending.m_rows)
        return false;
    pending.m_fields.swap(m_fields);
    pending.m_rows = m_rows;
    m_rows = NULL;
    pending.m_id = ++s_attemptId;
    return true;
}

BattleRow* BattleStorage::find(const Listener& who) const
{
    for (BattleRow* row = m_rows; row; row = row->next)
        if (row->generation == who.generation && !strcmp(row->module, who.module))
            return row;
    return NULL;
}

BattleMemory::BattleMemory(const Listener& who, int* left, int* right)
    : m_who(who), m_generation(who.generation), m_index(who.index), m_event(who.event),
      m_owner(BattleStorage::s_active), m_id(m_owner ? m_owner->m_id : 0), m_revision(0), m_pending(NULL), m_follow(NULL)
{
    const BattleRow* row = m_owner ? m_owner->find(who) : NULL;
    if (row) {
        m_revision = row->revision;
        memcpy(left, row->cells[0], sizeof row->cells[0]);
        memcpy(right, row->cells[1], sizeof row->cells[1]);
    } else {
        memset(left, 0, BattleCellCount * sizeof(int));
        memset(right, 0, BattleCellCount * sizeof(int));
    }
}

bool BattleMemory::sameAttempt() const
{
    if (m_owner != BattleStorage::s_active || m_generation != m_who.generation ||
        m_event != m_who.event || m_index != m_who.index || !activeListener(m_who))
        return false;
    return !m_owner || m_id == m_owner->m_id;
}

bool BattleMemory::current() const
{
    if (!sameAttempt())
        return false;
    if (!m_owner)
        return true;
    const BattleRow* row = m_owner->find(m_who);
    return m_revision == (row ? row->revision : 0);
}

bool BattleMemory::recall(BattleStack& actor, BattleStack& target)
{
    if (!m_owner || !current())
        return false;
    BattleRow* row = m_owner->find(m_who);
    if (!row || !row->actor.generation)
        return false;
    actor = row->actor;
    target = row->target;
    row->actor.generation = 0;
    m_revision = ++row->revision;
    return true;
}

// A stack keeps its own mark through death and revival. The next occupant
// of that slot has a new generation, even for the same creature type.
int BattleMemory::mark(const BattleStack& target) const
{
    if (!m_owner || !target.generation || unsigned(target.side) >= 2 ||
        unsigned(target.slot) > combatManager::MAX_COMBAT_ARMIES)
        return 0;
    const BattleRow* row = m_owner->find(m_who);
    if (!row)
        return 0;
    const StackCell& cell = row->marks[target.side][target.slot];
    return cell.generation == target.generation ? cell.value : 0;
}

bool BattleMemory::prepare(const MemoryEdit* left, const MemoryEdit* right,
                           const BattleStack* target, const MemoryEdit* mark)
{
    m_pending = NULL;
    if (!current()) {
        rejectRequest(m_who, "battle memory belongs to a different attempt or changed listener");
        return false;
    }
    int i;
    for (i = 0; i < BattleCellCount && !left[i].write && !right[i].write; ++i) {}
    m_mark = mark && mark->write ? mark : NULL;
    if (m_mark && (!target || !resolveStack(*target))) {
        rejectRequest(m_who, "stack memory needs the original occupant");
        return false;
    }
    m_target = target;
    if (i == BattleCellCount && !m_mark && !m_follow)
        return true;
    if (!m_owner) {
        rejectRequest(m_who, "battle memory needs an active encounter");
        return false;
    }
    BattleRow* row = m_owner->find(m_who);
    if (!row) {
        row = new BattleRow;
        memset(row, 0, sizeof *row);
        strcpy(row->module, m_who.module);
        row->generation = m_generation;
        row->next = m_owner->m_rows;
        m_owner->m_rows = row;
    }
    m_pending = row;
    m_edits[0] = left;
    m_edits[1] = right;
    return true;
}

void BattleMemory::commit()
{
    if (!m_pending)
        return;
    if (!current()) {
        rejectRequest(m_who, "stale battle memory");
        return;
    }
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < BattleCellCount; ++i)
            if (m_edits[side][i].write)
                m_pending->cells[side][i] = m_edits[side][i].value;
    if (m_mark) {
        StackCell& cell = m_pending->marks[m_target->side][m_target->slot];
        cell.generation = m_target->generation;
        cell.value = m_mark->value;
    }
    if (m_follow) {
        m_pending->actor = m_follow->actor;
        m_pending->target = m_follow->target;
    }
    ++m_pending->revision;
    m_pending = NULL;
}

namespace {
// The movement fields of the repair record in ERA_SystemOptionsExtension (0x100039C0).
// The port can write them in place, before serialization, and undo the change before the fight.
struct Stand {
    type_point place;
    int targetX, targetY;
    short targetZ;
    int maxMobility, currMobility;
    unsigned char facing;
    u32 flags;
    TSkillMastery flight, waterWalk;

    Stand() {}
    explicit Stand(const hero& who)
        : place(who.get_location()), targetX(who.targetX), targetY(who.targetY), targetZ(who.targetZ),
          maxMobility(who.maxMobility), currMobility(who.currMobility), facing(who.facing),
          flags(who.flags), flight(who.flightLevel), waterWalk(who.waterWalkLevel) {}

    bool sails() const { return (flags & hero::HERO_FLAG_IN_BOAT) != 0; }

    bool same(const Stand& other) const
    {
        return place == other.place && targetX == other.targetX && targetY == other.targetY && targetZ == other.targetZ &&
               maxMobility == other.maxMobility && currMobility == other.currMobility && facing == other.facing &&
               flags == other.flags && flight == other.flight && waterWalk == other.waterWalk;
    }

    void put(hero& who) const
    {
        who.mapX = place.x;
        who.mapY = place.y;
        who.mapZ = place.z;
        who.targetX = targetX;
        who.targetY = targetY;
        who.targetZ = targetZ;
        who.maxMobility = maxMobility;
        who.currMobility = currMobility;
        who.facing = facing;
        who.flags = flags;
        who.flightLevel = flight;
        who.waterWalkLevel = waterWalk;
    }
};

enum Progress { AtRest, NoStop, CanReturn, Fought };
Progress s_walk = AtRest;
const hero* s_walker;
THeroID s_id;
int s_owner;
Stand s_stand;
boat s_boat;
i32 s_history;

const char SaveName[] = "BATTLE!";
i32 s_savedHistory = -1;       // only while writing the battle slot

bool person(int player) { return unsigned(player) < kNumPlayers && gpGame->IsHuman(player); }

bool local(const hero& who)
{
    return gpGame->IsLocalHuman(who.playerOwner) && who.playerOwner == gpGame->GetLocalPlayerGamePos();
}

bool sameWalker(const hero& who)
{
    return s_walk == CanReturn && s_walker == &who && s_id == who.id && s_owner == who.playerOwner;
}

// GetHeroBoat can return an earlier boat left by the same hero. The plugin
// (0x10003E70 and 0x10003ED0) looks for a unique match on the old square.
boat* leftBehind()
{
    boat* found = NULL;
    for (unsigned i = 0; i < gpGame->boatPool.size(); ++i) {
        boat* ship = &gpGame->boatPool[i];
        if (ship->allocated && ship->id == s_boat.id && ship->type == s_boat.type &&
            ship->playerOwner == s_boat.playerOwner && ship->occupying_hero == s_id &&
            ship->get_location() == s_stand.place) {
            if (found)
                return NULL;
            found = ship;
        }
    }
    return found;
}

// A boat left on the beach covers the old map square. Remove it before placing the
// hero back on board and reverse the order when giving the game its live state back.
class BattleSave {
    hero& m_attacker;
    const Stand* m_after;
    boat* m_ship;
    boat m_unoccupied;
    bool m_berthed;
    bool m_standing;

    BattleSave(const BattleSave&);
    void operator=(const BattleSave&);

public:
    BattleSave(hero& attacker, const Stand* after, boat* ship, i32 count)
        : m_attacker(attacker), m_after(after), m_ship(ship), m_berthed(false), m_standing(attacker.is_on_map())
    {
        s_savedHistory = count;
        if (!m_after)
            return;
        attacker.restore_cell();
        if (m_ship) {
            m_berthed = m_ship->is_on_map();
            m_ship->restore_cell();
            m_unoccupied = *m_ship;
            *m_ship = s_boat;
        }
        s_stand.put(attacker);
        if (m_standing)
            attacker.obscure_cell();
    }

    ~BattleSave()
    {
        s_savedHistory = -1;
        if (!m_after)
            return;
        m_attacker.restore_cell();
        if (m_ship) {
            *m_ship = m_unoccupied;
            if (m_berthed)
                m_ship->obscure_cell();
        }
        m_after->put(m_attacker);
        if (m_standing)
            m_attacker.obscure_cell();
    }
};
}

Walk::Walk() { s_walk = NoStop; }
Walk::~Walk() { s_walk = AtRest; }

void beforeStep(const hero& walker)
{
    if (s_walk == AtRest || !plugins() || !settings().saveBeforeBattle)
        return;
    if (!local(walker) || !walker.get_location().is_valid()) {
        s_walk = NoStop;
        return;
    }
    // Over the water or over a mountain nobody can stop. Use the last safe
    // place on this walk, including the number of replay events at that point.
    if (walker.IsFlying(true) || walker.CanWalkOnWater(true)) {
        if (!sameWalker(walker))
            s_walk = NoStop;
        return;
    }
    if (walker.flags & hero::HERO_FLAG_IN_BOAT) {
        const boat* ship = gpGame->GetHeroBoat(walker.id, true);
        if (!ship || ship->get_location() != walker.get_location()) {
            s_walk = NoStop;
            return;
        }
        s_boat = *ship;
    }
    s_walk = CanReturn;
    s_walker = &walker;
    s_id = walker.id;
    s_owner = walker.playerOwner;
    s_stand = Stand(walker);
    s_history = gpGame->recordedEventCount();
}

void saveBeforeBattle(hero* attacker)
{
    if (!plugins() || !settings().saveBeforeBattle || !attacker || gbInCombat || s_savedHistory >= 0 || !local(*attacker))
        return;
    i32 count = gpGame->recordedEventCount();
    const Stand now(*attacker);
    const Stand* after = NULL;
    boat* ship = NULL;
    if (s_walk != AtRest) {
        if (!sameWalker(*attacker) || s_history > count)
            return;
        s_walk = Fought;
        count = s_history;
        if (!s_stand.same(now)) {
            // 0x10003AC8 accepts a changed position on land, including disembarkation.
            // A changed position at sea leaves the preceding save intact.
            if (now.sails())
                return;
            if (s_stand.sails()) {
                ship = leftBehind();
                if (!ship)
                    return;
            }
            after = &now;
        }
    }
    BattleSave save(*attacker, after, ship, count);
    gpGame->SaveGame(SaveName, true, false, true, false);
}

i32 eventsToSave(i32 count)
{
    return s_savedHistory >= 0 && s_savedHistory < count ? s_savedHistory : count;
}

void savedBattleSlot(const char* slot)
{
    if (s_savedHistory >= 0) {
        // 0x10002900: the edit field has no extension, but the selected file does.
        strcpy(saved_game_filename, SaveName);
        strcpy(lastSaveName, slot);
    }
}

namespace {
enum PrepareStage { Opening, Supplies, Route, Effects, Recruit, ReserveTroops, Blessings, Encounter };
enum PrepareMode { KeepMode, ManualMode, SpellsMode, ConserveMode, MenuMode, ConfirmMode };
enum PrepareRoute { KeepRoute, PlayRoute, EstimateRoute };

hero* participant(int id, int owner)
{
    if (unsigned(id) >= kNumHeroes || unsigned(owner) >= kNumPlayers)
        return NULL;
    hero* h = gpGame->GetHero(THeroID(id));
    return h && h->id == id && h->playerOwner == owner ? h : NULL;
}

void describeHero(BattlePrepare& e, const hero& h, const hero* rival)
{
    e.id = h.id;
    e.human = person(h.playerOwner);
    e.rival = rival ? int(rival->id) : -1;
    e.enemyHuman = rival && person(rival->playerOwner);
    e.level = h.Level;
    e.opponentLevel = rival ? rival->Level : 0;
    e.mana = h.mana;
    sprintf(e.hero, "%.15s", h.name);
    if (e.stage == Supplies) {
        e.capacity = h.GetMaxMana();
        for (int i = 0; i < HERO_BACKPACK_CAPACITY; ++i) {
            const type_artifact& item = h.get_backpack(i);
            if (item.type == eArtifactSpellScroll && unsigned(item.spell) < kNumSpells)
                e.scrolls[i] = akSpellTraits[item.spell].m_level;
        }
    } else if (e.stage == Effects) {
        for (int item = 0; item < kNumArtifactTypes && item < sizeof(e.worn)/sizeof(e.worn[0]); ++item)
            e.worn[item] = h.IsWieldingArtifact(TArtifact(item));
        e.show = gpGame->IsLocalHuman(h.playerOwner) && showMessage(h.playerOwner, CardsNotice);
        for (int i = 0; i < 4; ++i)
            e.power[i] = h.GetStoredPrimarySkill(i);
        e.unsignedStats = archRepairs();
        const float factor = h.GetIntelligenceFactor();
        // Use the same single-precision rounding for every proposed change.
        for (int n = 0; n < sizeof(e.capacityByKnowledge)/sizeof(e.capacityByKnowledge[0]); ++n) {
            const float capacity = n * 10 * factor;
            e.capacityByKnowledge[n] = int(capacity);
        }
        if (rival && handles(onSkillClash))
            e.mysticism = rival->SSLevel[eSecSkillMysticism];
    }
}

bool allowed(const BattlePrepare& e, const BattlePrepareResult& r)
{
    if (r.setEncounter) {
        if (e.stage != Encounter || e.attacker < 0 || (!r.roll && r.seed))
            return false;
    } else if (r.counter || r.roll || r.seed)
        return false;
    if (e.stage != Recruit && e.stage != ReserveTroops)
        for (int i = 0; i < 7; ++i)
            if (r.take[i])
                return false;
    bool pictures = false;
    for (int p = 0; p < 3; ++p)
        pictures = pictures || r.pictures[p].kind || r.pictures[p].id;
    const bool dose = pictures || r.fountain || r.recipient || r.morale || r.luck || r.sealMana;
    if (e.stage == Blessings) {
        if (r.mode || r.route || r.shortcut || r.consume || r.slot || r.mana || r.artifact ||
            r.borrowed || (r.more && e.step >= 5))
            return false;
        if (r.fountain)
            return !r.notice[0] && (!r.prompt[0] || e.leaders[r.recipient].human);
        return !dose && !r.prompt[0] && !r.change[0] && !r.change[1] && !r.change[2] && !r.change[3];
    }
    if (dose)
        return false;
    const bool choice = r.mode || (r.prompt[0] && !(e.stage == Recruit && e.localAttacker));
    const bool effect = r.borrowed || r.change[0] || r.change[1] || r.change[2] || r.change[3] || r.notice[0];
    const bool human = e.leftHuman || e.rightHuman;
    if (choice && (!human || (e.stage != Opening && e.stage != Route) ||
                   (r.mode == ConfirmMode && !r.prompt[0])))
        return false;
    if (r.route && (e.stage != Route || human))
        return false;
    if (r.shortcut && (e.stage != Route || !e.armies || e.attacker < 0 || (e.leftTroops && e.rightTroops)))
        return false;
    if ((r.more || r.consume) && e.stage != Supplies)
        return false;
    if (r.more && e.step >= 2)
        return false;
    if (r.consume && (e.scrolls[r.slot] <= 0 || r.mana <= 0))
        return false;
    if (effect && e.stage != Effects)
        return false;
    if (r.mana && ((!r.consume && e.stage != Effects) || e.mana + r.mana > SHRT_MAX ||
                   (r.mana < 0 && e.mana + r.mana < 0)))
        return false;
    return r.borrowed >= min(0, r.mana) && r.borrowed <= max(0, r.mana);
}

int chooseMode(const BattlePrepareResult& r)
{
    if (r.mode != MenuMode)
        return r.mode;
    static int answer = ManualCombat;
    const char* const rows[] = { modText("era.opt.map.quickCombatManual.menu"),
                                 modText("era.opt.map.quickCombatMana.menu"),
                                 modText("era.opt.map.quickCombatManaFree.menu") };
    const int selected = askRadio(modText("era.opt.map.quickCombat.menu"), rows, 3, answer);
    answer = selected < 0 ? ManualCombat : selected;
    return ManualMode + answer;
}
} // namespace

// A nested encounter owns its own choice while it runs, including its
// results window and the return to the adventure map.
BattlePreparation* BattlePreparation::s_current;
bool unseenBattle()
{
    return BattlePreparation::s_current && BattlePreparation::s_current->fullBattle();
}

// Quick estimates and empty-army shortcuts never call SetupCombat.
// They still need a clean retreat state before HeroLoses reads the flags.
void BattlePreparation::startAttempt()
{
    if (!m_map.sameMap())
        return;
    gbRetreatWin = gbSurrenderWin = false;
    if (m_attempt == 1)
        gbInCombat = 0;
    if (m_board && m_board == gpCombatManager) {
        m_board->winner = COMBAT_WINNER_NONE;
        m_board->SkeletonsCreated = 0;
        m_board->skeleton_type = eCreatureNone;
    }
}

// Prompts and consumables belong to the encounter. Retrying it only
// changes control, so no attempt can spend the same item or draw again.
BattlePreparation::BattlePreparation(const hero* left, int defender, MonsterEncounter* monsters)
    : m_map(MemoryActor::forMap()), m_board(gpCombatManager),
      m_outer(s_current), m_frame(LandmarkBattle::enter()), m_monsters(monsters),
      m_quick(gConfig.QuickCombat), m_spells(gConfig.AutoSpells),
      m_attacker(left ? int(left->playerOwner) : NO_PLAYER), m_defender(defender),
      m_chosen(false), m_full(false), m_shortcut(COMBAT_WINNER_NONE), m_attempt(1)
{
    memset(m_blessing, 0, sizeof m_blessing);
    m_blessing[0].id = m_blessing[1].id = -1;
    memset(m_reserve, 0, sizeof m_reserve);
    m_reserve[0].id = m_reserve[1].id = -1;
    memset(m_loan, 0, sizeof m_loan);
    m_loan[0].id = m_loan[1].id = -1;
    memset(&m_return, 0, sizeof m_return);
    if (m_outer && m_outer->m_map.sameMap()) {
        m_return.inCombat = gbInCombat;
        m_return.retreated = gbRetreatWin;
        m_return.surrendered = gbSurrenderWin;
        if (m_board && m_board == m_outer->m_board) {
            m_return.winner = m_board->winner;
            m_return.skeletons = m_board->SkeletonsCreated;
            m_return.unit = m_board->skeleton_type;
        }
    }
    startAttempt();
    s_current = this;
    if (m_frame && m_frame == LandmarkBattle::site())
        m_storage.takeOpening(m_frame->m_opening);
    phase(Opening, left, NULL, NULL, NULL);
}

void BattlePreparation::phase(int stage, const hero* left, const hero* right,
                              armyGroup* a, armyGroup* b)
{
    if (!handles(onBattlePrepare))
        return;
    const int id[2] = {left ? int(left->id) : -1, right ? int(right->id) : -1};
    const int owner[2] = {left ? int(left->playerOwner) : -1, right ? int(right->playerOwner) : -1};
    const MemoryActor map = MemoryActor::forMap();
    const bool moving = stage == Recruit || stage == ReserveTroops;
    const bool individual = moving || stage == Effects || stage == Supplies;
    if (moving && (!a || !b || a == b))
        return;
    for (int side = 0; side < (individual && stage != Recruit ? 2 : 1); ++side) {
        hero* lead = participant(id[side], owner[side]);
        if (individual && !lead)
            continue;
        int bribe = 0, lure = 0;
        if (moving) {
            Commander c;
            CommanderStatsResult stats;
            if (commanderState(lead, c) && c.status == 1 && commanderStats(lead, stats)) {
                bribe = stats.bribe;
                lure = stats.lure;
            }
        }
        Listener listener;
        for (bool more = firstListener(onBattlePrepare, listener); more; more = nextListener(listener)) {
            for (int step = 0; step < (stage == Blessings ? 6 : 3); ++step) {
                if (!map.current() || !activeListener(listener))
                    return;
                BattlePrepare e = {0};
                e.stage = stage;
                e.side = individual ? side : -1;
                e.id = e.rival = -1;
                e.attacker = id[0];
                e.defender = id[1];
                e.difficulty = gpGame->sSetup.difficulty;
                e.tutorial = gpGame->is_tutorial;
                e.leftHuman = person(m_attacker);
                e.rightHuman = person(m_defender);
                e.localAttacker = e.leftHuman && gpGame->IsLocalHuman(m_attacker);
                e.defendingPlayer = m_defender;
                e.remote = e.leftHuman && e.rightHuman &&
                    (!gpGame->IsLocalHuman(m_attacker) || !gpGame->IsLocalHuman(m_defender));
                e.preference = settings().quickCombatType;
                e.quick = gConfig.QuickCombat != 0;
                e.autoSpells = gConfig.AutoSpells != 0;
                e.full = m_full;
                e.shortcut = m_shortcut != COMBAT_WINNER_NONE;
                e.show = showMessage(e.leftHuman ? m_attacker : m_defender, CombatNotice);
                e.armies = a && b;
                e.leftTroops = a && a->HasCreatures();
                e.rightTroops = b && b->HasCreatures();
                e.step = step;
                if (individual) {
                    const hero* h = participant(id[side], owner[side]);
                    if (!h)
                        return;
                    describeHero(e, *h, participant(id[1-side], owner[1-side]));
                }
                if (moving) {
                    const armyGroup& own = side ? *b : *a;
                    const armyGroup& enemy = side ? *a : *b;
                    for (int i = 0; i < 7; ++i) {
                        e.army[i].unit = own.armies[i];
                        e.army[i].count = own.armies[i] < 0 ? 0 : max(0, own.numTroops[i]);
                        e.enemy[i].unit = enemy.armies[i];
                        e.enemy[i].count = enemy.armies[i] < 0 ? 0 : max(0, enemy.numTroops[i]);
                    }
                    e.bribe = bribe;
                    e.lure = lure;
                }
                if (stage == Blessings)
                    describeBlessings(e);
                if (stage == Encounter) {
                    m_monsters->describe(e.encounter);
                    challenge(e.options);
                }
                BattlePrepareResult r = {0};
                if (!emitOne(listener, e, r))
                    break;
                if (!allowed(e, r)) {
                    rejectRequest(listener, "invalid battle preparation or phase");
                    break;
                }
                if (stage == Encounter) {
                    if (r.setEncounter && map.current() && activeListener(listener) && left &&
                        left->id == e.attacker && left->playerOwner == owner[0]) {
                        store(KarmicBattles, e.attacker, r.counter);
                        m_monsters->m_counter = r.counter;
                        m_monsters->m_roll = r.roll;
                        m_monsters->m_seed = r.seed;
                    }
                } else if (stage == Blessings) {
                    if (!offer(listener, e, r)) {
                        rejectRequest(listener, "invalid or stale battle blessing");
                        break;
                    }
                } else if (moving) {
                    hero* h = participant(e.id, owner[side]);
                    hero* rival = participant(id[1-side], owner[1-side]);
                    if (!h || !transfer(listener, e, r, *h, rival, side ? *b : *a, side ? *a : *b,
                                        stage == ReserveTroops))
                        rejectRequest(listener, "invalid or stale transfer of combat troops");
                } else if (!individual) {
                    const int mode = chooseMode(r);
                    if (mode == ConfirmMode)
                        NormalDialog(r.prompt, NORMAL_DIALOG_YESNO);
                    if (!activeListener(listener) || !map.current())
                        return;
                    if (mode == ConfirmMode)
                        gConfig.QuickCombat = gpWindowManager->dialogReturn == DIALOG_RETURN_ACCEPT;
                    else if (mode != KeepMode) {
                        gConfig.QuickCombat = mode != ManualMode;
                        m_chosen = mode != ManualMode;
                        gConfig.AutoSpells = m_chosen ? mode == SpellsMode : m_spells;
                    }
                    if (r.route != KeepRoute)
                        m_full = r.route == PlayRoute;
                    if (r.shortcut)
                        m_shortcut = e.leftTroops ? COMBAT_WINNER_LEFT : COMBAT_WINNER_RIGHT;
                } else {
                    hero* h = participant(e.id, owner[side]);
                    if (!h || h->mana != e.mana)
                        return;
                    if (r.consume)
                        h->clearBackpackSlot(r.slot);
                    h->mana = short(h->mana + r.mana);
                    if (stage == Effects && (r.borrowed || r.change[0] || r.change[1] ||
                                             r.change[2] || r.change[3])) {
                        Loan& loan = m_loan[side];
                        loan.id = e.id;
                        loan.owner = owner[side];
                        for (int i = 0; i < 4; ++i) {
                            loan.stats[i] += r.change[i];
                            h->AdjustPrimarySkill(i, r.change[i]);
                        }
                        loan.mana += r.borrowed;
                    }
                    if (r.notice[0] && e.show)
                        NormalDialog(r.notice, NORMAL_DIALOG_DEFAULT, -1, -1, RES_ARTIFACT, r.artifact);
                }
                if (!r.more)
                    break;
            }
        }
    }
}

MonsterEncounter::MonsterEncounter(const hero& attacker, int unit, int count)
    : m_map(MemoryActor::forMap()), m_id(attacker.id), m_owner(attacker.playerOwner),
      m_unit(unit), m_count(count), m_counter(0), m_roll(0), m_seed(0),
      m_human(false), m_simulated(false), m_started(false), m_ready(false)
{}

void MonsterEncounter::describe(BattleEncounter& out) const
{
    out.unit = m_unit;
    out.count = m_count;
    out.human = m_human;
    out.counter = m_counter;
    out.roll = m_roll;
    out.seed = m_seed;
}

void BattlePreparation::encounter(const hero* left, const hero* right, bool human, bool simulated)
{
    if (!m_monsters || !plugins() || m_monsters->m_started || !left || unsigned(left->id) >= kNumHeroes)
        return;
    m_monsters->m_started = true;
    m_monsters->m_human = human;
    m_monsters->m_simulated = simulated;
    m_monsters->m_counter = read(KarmicBattles, left->id);
    phase(Encounter, left, right, NULL, NULL);
}

bool BattlePreparation::wandering(BattleEncounter& out)
{
    if (!s_current || !s_current->m_storage.active() || !s_current->m_monsters ||
        !s_current->m_monsters->m_started)
        return false;
    s_current->m_monsters->describe(out);
    return true;
}

bool MonsterEncounter::settle(bool won, bool human)
{
    if (!m_started)
        return true;
    if (!m_map.sameMap())
        return false;
    if (!m_ready)
        return true;
    m_ready = false;
    if (!won)
        return true;
    if (!m_storage.active())
        return false;
    hero* lead = participant(m_id, m_owner);
    if (!lead)
        return false;
    BattleEncounter encounter;
    describe(encounter);
    hero* sides[] = {lead, NULL};
    return fieldRewards(FieldAdventure, sides, 0, human, NULL, NULL, &encounter, m_simulated) &&
           m_map.sameMap() && participant(m_id, m_owner) == lead;
}

void BattlePreparation::supplies(const hero* left, const hero* right, armyGroup* a, armyGroup* b)
{
    phase(Recruit, left, right, a, b);
    phase(Supplies, left, right, NULL, NULL);
}

void BattlePreparation::reserves(const hero* left, const hero* right, armyGroup* a, armyGroup* b)
{
    phase(ReserveTroops, left, right, a, b);
}

void BattlePreparation::route(const hero* left, const hero* right, armyGroup* a, armyGroup* b)
{
    phase(Route, left, right, a, b);
    // The strategic estimator skips orders and round openings. A fight
    // using these rules must run the same tactical engine, without UI.
    if (!m_full && !(unsigned(m_attacker) < kNumPlayers && gpGame->IsHuman(m_attacker)) &&
        !(unsigned(m_defender) < kNumPlayers && gpGame->IsHuman(m_defender)) && !gbGoSolo &&
        (Rules::tactical(left, a) || Rules::tactical(right, b)))
        m_full = true;
}

void BattlePreparation::effects(const hero* left, const hero* right)
{
    if (!handles(onBattlePrepare))
        return;
    for (int side = 0; side < 2; ++side) {
        const hero* h = side ? right : left;
        if (h && unsigned(h->id) < kNumHeroes && unsigned(h->playerOwner) < kNumPlayers) {
            m_blessing[side].id = h->id;
            m_blessing[side].owner = h->playerOwner;
            m_blessing[side].sealed = -1;
        }
    }
    phase(Blessings, left, right, NULL, NULL);
    phase(Effects, left, right, NULL, NULL);
}

void BattlePreparation::restore()
{
    if (!m_map.sameMap())
        return;
    for (int side = 0; side < 2; ++side) {
        restoreBlessing(side);
        Loan& loan = m_loan[side];
        if (loan.id < 0)
            continue;
        hero* h = gpGame->GetHero(THeroID(loan.id));
        if (h && h->id == loan.id && (h->playerOwner < 0 || h->playerOwner == loan.owner)) {
            for (int i = 0; i < 4; ++i)
                h->AdjustPrimarySkill(i, -loan.stats[i]);
            h->mana = short(max(0, min(SHRT_MAX, h->mana - loan.mana)));
        }
        memset(&loan, 0, sizeof loan);
        loan.id = -1;
    }
}

BattlePreparation::~BattlePreparation()
{
    restore();
    if (m_monsters && m_monsters->m_started)
        m_monsters->m_ready = m_storage.deferRewards(m_monsters->m_storage);
    if (m_storage.hasTurns())
        keepBattleSettings();
    if (m_map.sameMap()) {
        // A nested battle can complete while the original result window
        // or a level-up dialog still needs the attacker's outcome.
        gbInCombat = m_return.inCombat;
        gbRetreatWin = m_return.retreated;
        gbSurrenderWin = m_return.surrendered;
        if (m_outer && m_outer->m_map.sameMap() && m_board && m_board == m_outer->m_board &&
            m_board == gpCombatManager) {
            m_board->winner = m_return.winner;
            m_board->SkeletonsCreated = m_return.skeletons;
            m_board->skeleton_type = TCreatureType(m_return.unit);
        }
    }
    s_current = m_outer;
    LandmarkBattle::leave(m_frame);
    byHand();
    gConfig.QuickCombat = m_quick;
}

void BattlePreparation::retry()
{
    ++m_attempt;
    if (m_storage.hasTurns())
        keepBattleSettings();
    startAttempt();
    m_storage.retry();
    LandmarkBattle::retry();
    byHand();
}

void BattlePreparation::byHand()
{
    gConfig.QuickCombat = 0;
    if (m_chosen)
        gConfig.AutoSpells = m_spells;
    m_chosen = false;
}
}
