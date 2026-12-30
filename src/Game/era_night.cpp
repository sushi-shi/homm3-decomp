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
#include "era.h"
#include "era_skills.h"
#include "era_changes.h"
#include "era_inventory.h"
#include "era_relics.h"
#include "era_visits.h"
#include "module_memory.h"
#include "era_creatures.h"
#include "era_ranks.h"
#include "era_night.h"
#include "era_deploy.h"
#include "era_site_battle.h"
#include "era_actions.h"
#include "era_rounds.h"
#include "encounter.h"
#include "era_dialog.h"
#include "era_battle_memory.h"
#include "era_window.h"
#include "era_sites.h"
#include "army.h"
#include "resourcemanager.h"
#include "soundmgr.h"
#include "cmbtmgr.h"
#include "combatwindow.h"
#include "path.h"
#include "advmgr.h"
#include "inputmgr.h"
#include "message.h"
#include "spelldefs.h"
#include "era_store.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

// The original game links this function, but no header declares it.
void do_monster_join_dialog(hero* inHero, TCreatureType type, int amount);

namespace Era {
// Store the terms of an encounter, so returning with enough money or
// loading a save never rerolls the price, the guards or the lesson.
static void eraseNight(int key)
{
    for (int i = 0; i < 7; ++i)
        store(NightEvents, key+i, 0);
}

static bool inside(const type_point& point)
{
    return point.x >= 0 && point.x < MAP_WIDTH && point.y >= 0 && point.y < MAP_HEIGHT &&
        point.z >= 0 && point.z < gpGame->GetNumMapLevels();
}

bool freeLand(const type_point& point)
{
    if (!inside(point))
        return false;
    const NewmapCell& c = *gpGame->get_cell(point);
    // TR:P and TR:E test bits 0 and 4 of the high byte of cellFlags.
    return c.GroundSet < eTerrainWater && c.Passable && !c.IsBlocked && !c.is_trigger && c.type == NOTHING;
}

static void writeSite(int k, const NightSite& s)
{
    store(NightEvents, k, s.kind+1);
    store(NightEvents, k+1, s.resource);
    store(NightEvents, k+2, s.quantity);
    store(NightEvents, k+3, s.unit);
    store(NightEvents, k+4, s.other);
    store(NightEvents, k+5, s.subtype);
    store(NightEvents, k+6, s.variant);
}

static bool sameSite(int k, const NightSite& s)
{
    return read(NightEvents,k)==s.kind+1 && read(NightEvents,k+1)==s.resource &&
        read(NightEvents,k+2)==s.quantity && read(NightEvents,k+3)==s.unit &&
        read(NightEvents,k+4)==s.other && read(NightEvents,k+5)==s.subtype &&
        read(NightEvents,k+6)==s.variant;
}

bool plantNight(const type_point& point, const NightSite& s)
{
    if (!freeLand(point) || read(NightEvents,tile(point)*8))
        return false;
    writeSite(tile(point)*8,s);
    return true;
}

void readCompany(Company& row, hero* owner, int slot)
{
    armyGroup& group = owner->heroArmy;
    row.unit = group.armies[slot];
    if (!unitAvailable(row.unit) || group.numTroops[slot] < 1) {
        row.unit = -1;
        return;
    }
    const TCreatureTypeTraits& t = akCreatureTypeTraits[row.unit];
    row.level = t.level;
    row.count = group.numTroops[slot];
    row.fight = t.baseFightValue;
    row.hp = t.hitPoints;
    row.price = t.cost[GOLD];
    int maximum;
    row.experience = training(group, slot, maximum);
    row.tenth = rankTen(group, slot);
    row.living = (t.attributes & creatureAlive) != 0;
    row.shooter = (t.attributes & creatureShootingArmy) != 0;
    row.flyer = (t.attributes & creatureFlyingArmy) != 0;
    row.undead = (t.attributes & creatureUndead) != 0;
}

// The rule on the hero screen shows and changes the same fields.
static const char Company[] = "night_patrols.company", Resting[] = "night_patrols.resting";

int assassins(int heroId) { return Store::get(Company, Store::ScopeHero, heroId); }
static bool resting(int heroId) { return Store::get(Resting, Store::ScopeHero, heroId) != 0; }
void rouseAssassins(int heroId) { Store::set(Resting, Store::ScopeHero, heroId, 0); }

static void enlist(int heroId, int count)
{
    count += assassins(heroId);
    Store::set(Company, Store::ScopeHero, heroId, min(count, 1000000));
}

// A hero page, dialog or combat can remove or replace a hero. Only
// reacquire the original hero for this owner on the same turn.
class NightHero {
    THeroID m_id;
    int m_owner, m_day, m_seat;
    int m_x, m_y, m_z;
    MemoryActor m_actor;
public:
    explicit NightHero(const hero& h) : m_id(h.id), m_owner(h.playerOwner),
        m_day(gpGame->get_current_turn()), m_seat(giCurPlayer), m_x(h.mapX), m_y(h.mapY), m_z(h.mapZ),
        m_actor(m_owner < 0 ? MemoryActor::forMap() : MemoryActor::forHero(m_id,m_owner)) {}

    // Only the battle return may bind this visit to a new rematch
    // generation. A different map or a modal answer always expires.
    hero* resume()
    {
        if (m_owner >= 0 && !m_actor.current() && m_actor.sameMap())
            m_actor = MemoryActor::forHero(m_id,m_owner);
        return get();
    }

    hero* get() const
    {
        if (!m_actor.current() || unsigned(m_id)>=kNumHeroes || m_seat!=giCurPlayer || m_day!=gpGame->get_current_turn())
            return NULL;
        hero* h=gpGame->GetHero(m_id);
        return h && h->id==m_id && h->playerOwner==m_owner &&
            h->mapX==m_x && h->mapY==m_y && h->mapZ==m_z ? h : NULL;
    }
};

// A card offer is a single transaction. Its response is separate from
// all ordinary one- and two-option visit operations.
static bool validCards(const AdventureUse& e, const AdventureUseResult& result)
{
    static const AdventureOption empty[2] = {{0}};
    if (result.mode != AdventureCards || result.pick > 1 || result.see || result.text[0] ||
        result.badge || result.caption[0] || result.hint[0] ||
        result.pictures[0].kind || result.pictures[0].id || result.pictures[1].kind || result.pictures[1].id ||
        result.pictures[2].kind || result.pictures[2].id ||
        memcmp(result.options,empty,sizeof(empty)))
        return false;
    const SearchParty& party = e.search;
    const VisitCards& r = result.cards;
    if (r.spendMana > party.mana || !canAdjust(e.offer.visit.wallet,r.payment) ||
        (r.guards >= 0 && (!unitAvailable(r.guards) || !r.count)) ||
        (r.ally >= 0 && (!unitAvailable(r.ally) || !r.aided)) ||
        (r.exchange >= 0 && (!unitAvailable(r.exchange) || r.slot < 0 || !r.amount || r.train)) ||
        (r.train && (r.slot < 0 || !party.troops[r.slot].tenth)) ||
        (r.revise && (!r.look || (!r.train && r.exchange < 0))) ||
        (r.buy >= 0 && (r.buy >= kNumArtifacts || !akArtifactTraits[r.buy].m_name ||
                       party.site.kind != HiddenMerchant || r.buy != party.site.subtype)) ||
        (r.sell >= 0 && (r.look || party.site.kind != HiddenHoarder ||
                         party.inventory.pack[r.sell] < 7 || party.inventory.pack[r.sell] > 108)))
        return false;
    for (int i = 0; i < 3; ++i) {
        const Picture& card = r.pictures[i];
        if (card.kind >= 0 && !validDialogPicture(card.kind,card.id))
            return false;
    }
    for (int j = 0; j < 8; ++j) {
        const Picture& gain = r.gains[j];
        if (gain.kind >= 0 && !validDialogPicture(gain.kind,gain.id))
            return false;
    }
    return true;
}

static bool sampleParty(const Listener& listener, AdventureUse& e, hero& who, const type_point& point)
{
    SearchParty& party = e.search;
    if (!activeListener(listener) ||
        !snapshotVisit(e.offer.visit,who,point,gpGame->IsHuman(who.playerOwner),VisitOriginSearch,NOTHING,-1) ||
        !readMemory(listener,MemoryActor::forHero(who.id,who.playerOwner),e.memory))
        return false;
    party.mana = who.mana;
    party.movement = who.currMobility;
    memset(party.troops,0,sizeof(party.troops));
    for (int i=0; i<7; ++i)
        readCompany(party.troops[i],&who,i);
    snapshotInventory(party.inventory,who);
    if (party.site.kind == HiddenMerchant && unsigned(party.site.subtype) < kNumArtifacts) {
        const int id = party.site.subtype;
        party.wearing = who.IsWieldingArtifact(TArtifact(id));
        for (int slot = 0; slot < kNumArtifactSlots; ++slot)
            party.fits[slot] = akArtifactTraits[id].getAllowableSlots()[slot] != 0;
    }
    if (party.site.kind == HiddenHoarder)
        for (int slot = 0; slot < HERO_BACKPACK_CAPACITY; ++slot) {
            const int item = party.inventory.pack[slot];
            if (unsigned(item) < kNumArtifacts) {
                party.prices[slot] = max(0,akArtifactTraits[item].m_cost);
                party.quality[slot] = akArtifactTraits[item].m_class;
            }
        }
    return true;
}

static bool proposeCards(const Listener& listener, const AdventureUse& e, AdventureUseResult& r)
{
    memset(&r,0,sizeof(r));
    if (!emitOne(listener,e,r) || r.mode == AdventurePass)
        return false;
    if (!validCards(e,r)) {
        rejectRequest(listener,"invalid encounter, card or payment");
        return false;
    }
    return true;
}

enum NightAnswer { NightDeclined, NightAccepted, NightExpired };

// ES_795_ShowDialog, lines 223 to 293: opt795_2.txt and opt795_3.txt.
// +--------------------------------+
// | [hero]  [title of   ] [visitor]|
// |         [the event  ]          |
// |  what the hero meets           |
// |     [card]   [card]   [card]   |
// |      sign     sign     sign    |
// | [no]       question?      [ok] |
// |     hint of the item below     |
// +--------------------------------+
class CardWindow : public WindowDriver {
    enum { Accept = 1, Decline = 2, Words = 7, Question = 8, HeroFrame = 9, Portrait = 10, Visitor = 12,
           Card = 14, Sign = 15, Step = 3, Title = 30, Center = 1, Cards = 3 };
    NightHero m_actor;
    Listener m_listener;
    AdventureUse& m_event;
    AdventureUseResult& m_result;
    VisitCards& m_words;

    // The place of a picture: with two of them the one in the middle is missing.
    int place(int picture) const { return picture && !three() ? picture + 1 : picture; }

    static void card(WindowResult& r, int item, const Picture& picture)
    {
        const char* file = "opt795he.def";
        int frame = picture.id;
        if (picture.kind == RES_MONSTER) {
            file = "twcrport.def";
            frame += 2;
        } else if (picture.kind == RES_ARTIFACT) {
            file = "artifact.def";
        } else if (picture.kind >= RES_PRIMARY_SKILL_ATTACK) {
            file = "opt795ps.def";
            frame = picture.kind == RES_MANA ? 5 : picture.kind - RES_PRIMARY_SKILL_ATTACK;
        } else if (picture.kind == RES_EXPERIENCE) {
            file = "opt795ps.def";
            frame = 4;
        } else if (picture.kind >= 0) {
            file = "BoRes.def";
            frame = picture.kind > GOLD ? 8 : picture.kind;
        }
        setSprite(r, item, file, frame);
    }

    void paint(WindowResult& r, const hero& who)
    {
        change(r, WindowChangePicture, Portrait, 0, akHeroTraits[who.portrait].m_large_portrait_name);
        card(r, Visitor, m_words.visitor);
        setText(r, Words, m_words.text);
        setText(r, Question, m_words.question);
        setFrame(r, Title, m_event.search.site.kind);
        for (int i = 0; i < Cards && m_words.pictures[i].kind >= 0; ++i) {
            card(r, Card + Step * place(i), m_words.pictures[i]);
            setText(r, Sign + Step * place(i), m_words.captions[i]);
        }
        setHint(r, Accept, m_words.hints[0]);
        setHint(r, Decline, m_words.hints[1]);
        setHint(r, HeroFrame, m_words.hints[2]);
    }

public:
    NightAnswer choice;

    CardWindow(const NightHero& actor, const Listener& listener, AdventureUse& event, AdventureUseResult& result)
        : m_actor(actor), m_listener(listener), m_event(event), m_result(result),
          m_words(result.cards), choice(NightDeclined) {}

    bool three() const { return m_words.pictures[Cards - 1].kind >= 0; }

    virtual void answer(const Window& e, WindowResult& r)
    {
        const Adventure& visit = m_event.offer.visit;
        const type_point point(visit.x,visit.y,visit.z);
        hero* who = m_actor.get();
        if (!who || !activeListener(m_listener) || !sameSite(tile(point)*8,m_event.search.site)) {
            choice = NightExpired;
            r.close = WindowCloseCancel;
        } else if (e.action == WindowActionOpen)
            paint(r,*who);
        else if (e.action == WindowActionRelease) {
            if (e.item == Accept || e.item == Decline) {
                choice = e.item == Accept ? NightAccepted : NightDeclined;
                r.close = choice == NightAccepted ? WindowCloseAccept : WindowCloseCancel;
            } else if (e.item == HeroFrame && m_words.look) {
                HeroView(who->id, 1, 0, false);
                who = m_actor.get();
                // Reprice a lesson or conversion against the edited party.
                // Neither offer draws random numbers. The player still has
                // to choose Accept on the revised cards.
                const bool revise = m_words.revise;
                const bool layout = three();
                if (!who || !activeListener(m_listener) || !sameSite(tile(point)*8,m_event.search.site) ||
                    (revise && (!sampleParty(m_listener,m_event,*who,point) ||
                                !proposeCards(m_listener,m_event,m_result) || layout != three()))) {
                    choice = NightExpired;
                    r.close = WindowCloseCancel;
                } else if (revise)
                    paint(r,*who);
            } else if (e.item == Card && m_words.pictures[0].kind == RES_ARTIFACT) {
                r.box.kind = BoxPopup;
                r.box.pictures[0].kind = RES_ARTIFACT;
                r.box.pictures[0].number = m_words.pictures[0].id;
                strncpy(r.box.text, akArtifactTraits[m_words.pictures[0].id].m_description, sizeof(r.box.text) - 1);
            }
        }
    }
};

static NightAnswer askCards(const NightHero& actor, const Listener& listener,
                            AdventureUse& e, AdventureUseResult& r)
{
    // ES_795_ShowDialog, lines 229-232, reads the Go Solo flag at 0x691259.
    if (gbGoSolo)
        return NightDeclined;
    CardWindow driver(actor,listener,e,r);
    WindowState state;
    showWindow(driver.three() ? WindowKindNightThree : WindowKindNightTwo,state,&driver);
    return driver.choice;
}

static void tell(const char* text)
{
    if (text[0])
        NormalDialog(text, NORMAL_DIALOG_DEFAULT);
}

// Lines 851 to 861. The battle starts with a single pikeman.
void joinConflict(armyGroup& enemy)
{
    RescueTroops* rescue = LandmarkBattle::rescue();
    if (!rescue)
        return;
    BattleDeploy plan = {0};
    plan.enemy = rescue->enemy;
    plan.enemies = rescue->enemies;
    plan.rescueHex = rescue->hex;
    rescueDeployment(plan);
    enemy.Initialize();
    rescue->hex = plan.rescueHex;
    for (int i = 0; i < plan.groups; ++i) {
        enemy.armies[i] = TCreatureType(plan.enemy);
        enemy.numTroops[i] = plan.enemies / plan.groups;
    }
}

// Line 870, "BF:C": nothing is put on the field (0x4627BC), and nothing drawn for it.
bool openField()
{
    return LandmarkBattle::rescue() != NULL;
}

// Lines 866 to 872: an open field, with the troops in the middle.
void joinBattle(combatManager& battle)
{
    RescueTroops* rescue = LandmarkBattle::rescue();
    if (!rescue)
        return;
    // Rematches build a new battlefield. Count only the final deployment.
    rescue->left = 0;
    army* stack = battle.AddArmy(COMBAT_ATTACKER, TCreatureType(rescue->type), rescue->count,
                                  rescue->hex, 0, 0);
    rescue->slot = stack ? stack->index : -1;
    rescue->generation = stack ? stackGeneration(*stack) : 0;
}

// Lines 874 to 886: those raised for this battle only do not count.
void finishRescue()
{
    RescueTroops* rescue = LandmarkBattle::rescue();
    if (!rescue || !gpCombatManager || unsigned(rescue->slot)>=combatManager::MAX_COMBAT_ARMIES)
        return;
    const army& stack = gpCombatManager->Armies[COMBAT_ATTACKER][rescue->slot];
    if (rescue->generation && stackGeneration(stack) == rescue->generation &&
        stack.armyType == rescue->type && stack.index == rescue->slot && stack.group == COMBAT_ATTACKER) {
        int permanent = stack.numTroops - stack.numTroopsBattleResurrected;
        rescue->left = max(0,min(rescue->count,permanent));
    }
}

// A choice between gold and troops shows what the player's treasury
// can actually receive, including an award that pays down existing debt.
static int offeredGold(const Wallet& purse, int units, int each)
{
    __int64 value = static_cast<__int64>(units)*each;
    int space = INT_MAX-max(0,purse.resources[GOLD]);
    return value<space ? int(value) : space;
}

// Lines 819 to 847. The displayed gold and the credit use the same
// per-survivor offer, with no second payment when the troops join.
static void rewardRescue(const NightHero& actor, int survivors, const VisitCards& r)
{
    hero* who = actor.get();
    Wallet purse;
    if (!who || survivors < 1 || !snapshotWallet(purse,who->playerOwner))
        return;
    ResourceDelta payment = {{0}};
    int amount = offeredGold(purse,survivors,r.gold);
    payment.change[GOLD] = amount;
    std::vector<type_dialog_resource> pictures;
    if (survivors == r.aided) {
        addPicture(pictures, RES_MONSTER, MAKELONG(r.ally, r.aided));
        addPicture(pictures, GOLD, amount);
        if (askPictures(r.done, pictures, NORMAL_DIALOG_CHOOSE, NULL) == DIALOG_RETURN_CHOICE_1) {
            who = actor.get();
            if (!who)
                return;
            if (!who->heroArmy.Add(TCreatureType(r.ally), r.aided, -1))
                do_monster_join_dialog(who, TCreatureType(r.ally), r.aided);
            refreshMapLocators();
            return;
        }
    } else {
        addPicture(pictures, GOLD, amount);
        askPictures(r.partly, pictures, NORMAL_DIALOG_DEFAULT, NULL);
    }
    if (actor.get() && canAdjust(purse,payment)) {
        applyChange(purse,payment);
        refreshMapResources();
    }
}

// Keep the temporary formation local even on a leave-game exception.
class RescueBattle {
    LandmarkBattle m_field;
    NightHero m_actor;
    unsigned char m_formation;
public:
    RescueBattle(RescueTroops* plan, hero& who)
        : m_field(plan), m_actor(who), m_formation(who.formation)
    {
        if (plan)
            who.formation &= ~hero::PlacementFormation;
    }
    ~RescueBattle()
    {
        hero* who = m_actor.resume();
        if (who && LandmarkBattle::rescue())
            who->formation = m_formation;
    }
};

int rescueFight(hero& who, const type_point& point, int enemy, int count,
                int ally, int aided, int& survivors)
{
    survivors = 0;
    const int size = gpGame->worldMap.GetMapSize();
    if (!gpAdvManager || !unitAvailable(enemy) || count < 1 ||
        (ally >= 0 && (!unitAvailable(ally) || aided < 1)) ||
        point.x < 0 || point.y < 0 || point.x >= size || point.y >= size ||
        point.z < 0 || point.z >= gpGame->GetNumMapLevels())
        return COMBAT_WINNER_NONE;
    RescueTroops plan = {ally, aided, 0, enemy, count, -1, 94, 0};
    RescueBattle fight(ally >= 0 ? &plan : NULL, who);
    const int unit = ally >= 0 ? eCreaturePikeman : enemy;
    int number = ally >= 0 ? 1 : count;
    const int winner = gpAdvManager->CombatMonsterEvent(&who, TCreatureType(unit), &number,
        gpGame->get_cell(point), point, eCreatureNone, 0, 0, eCreatureNone, 0, 0);
    survivors = plan.left;
    return winner;
}

static bool defend(NightHero& actor, const type_point& point, const VisitCards& r)
{
    hero* who = actor.get();
    if (!who)
        return false;
    int survivors;
    const int winner = rescueFight(*who, point, r.guards, r.count, r.ally, r.aided, survivors);
    if (winner != COMBAT_WINNER_LEFT || !actor.resume())
        return false;
    if (r.ally >= 0)
        rewardRescue(actor, survivors, r);
    return true;
}

// Check the target against the last card the player accepted. Even a
// callback between accepting the offer and closing the window can move it.
static bool sameTroops(hero& who, const SearchParty& e, const VisitCards& r)
{
    Company live = {0};
    readCompany(live,&who,r.slot);
    const Company& shown = e.troops[r.slot];
    return live.unit==shown.unit && live.count==shown.count && live.level==shown.level &&
        live.experience==shown.experience && live.tenth==shown.tenth &&
        live.hp==shown.hp && live.fight==shown.fight && live.living==shown.living &&
        live.shooter==shown.shooter && live.flyer==shown.flyer && live.undead==shown.undead;
}

static bool resolveCards(NightHero actor, const Listener& listener, const type_point& point,
                         AdventureUse& request, bool interactive)
{
    AdventureUseResult answerData;
    if (!proposeCards(listener,request,answerData))
        return false;
    const SearchParty& e = request.search;
    const Adventure& visit = request.offer.visit;
    const VisitCards& r = answerData.cards;
    const int key = tile(point)*8;
    hero* traveler = actor.get();
    if (!traveler || (r.primary >= 0 && primaryRoom(traveler,r.primary) < r.points))
        return false;
    if (visit.human ? !interactive : !answerData.pick) {
        eraseNight(key);
        return true;
    }
    const NightAnswer answer = visit.human ? askCards(actor,listener,request,answerData) : NightAccepted;
    if (answer==NightExpired || !actor.get() || !activeListener(listener) || !sameSite(key,e.site))
        return true;
    if (answer==NightDeclined) {
        eraseNight(key);
        tell(r.refuse);
        return true;
    }
    if (r.guards>=0) {
        eraseNight(key);
        if (!interactive || !defend(actor,point,r) || r.ally>=0)
            return true;
    }
    hero* who = actor.get();
    if (!who || !activeListener(listener) || r.spendMana>who->mana ||
        (r.sell>=0 && who->get_backpack(r.sell).type!=e.inventory.pack[r.sell]) ||
        (r.primary >= 0 && primaryRoom(who,r.primary) < r.points) ||
        ((r.train || r.spendMovement) && who->currMobility!=e.movement) ||
        ((r.train || r.exchange>=0) && (!matchesArmy(visit.army,who->heroArmy) || !sameTroops(*who,e,r))))
        return true;
    Wallet purse = visit.wallet;
    // A won guard fight can itself award resources. Only the survivor
    // receives that site's credit, against the new balance.
    if (r.guards>=0 && !snapshotWallet(purse,who->playerOwner))
        return true;
    const ResourceDelta& payment = r.payment;
    if (!canAdjust(purse,payment))
        return true;
    if (r.buy>=0 && !canReceiveArtifact(who,r.buy,false)) {
        if (visit.human)
            tell(who->get_backpack_error(TArtifact(r.buy)).c_str());
        return true;
    }

    // Reserve the payment and the site before GiveArtifact can trigger
    // assembly or a victory. Placement failure returns before either action.
    if (r.guards<0)
        eraseNight(key);
    applyChange(purse,payment);
    if (r.buy>=0) {
        if (!who->GiveArtifact(TArtifact(r.buy),true,true)) {
            if (!actor.get() || !activeListener(listener))
                return true;
            Wallet charged;
            ResourceDelta refund = {{0}};
            for (int i=0; i<8; ++i)
                refund.change[i] = -payment.change[i];
            if (snapshotWallet(charged,purse.player) && canAdjust(charged,refund))
                applyChange(charged,refund);
            if (!read(NightEvents,key))
                writeSite(key,e.site);
            return true;
        }
        who = actor.get();
        if (!who)
            return true;
    }
    if (r.sell>=0)
        who->clearBackpackSlot(r.sell);
    // Events 1 to 5 and 7 call UN:R2. Hiring assassins at line 960
    // uses OW:R alone, which also paints the new balance (0x7100E5).
    if (visit.human && r.refresh)
        refreshMapResources();
    who->mana -= r.spendMana;
    if (r.spendMovement)
        who->currMobility = who->currMobility > r.spendMovement ? who->currMobility-r.spendMovement : 0;
    if (r.primary >= 0)
        who->AdjustPrimarySkill(r.primary, r.points);
    if (r.exchange >= 0) {
        Troops::leave(who->heroArmy, r.slot);
        who->heroArmy.armies[r.slot] = TCreatureType(r.exchange);
        who->heroArmy.numTroops[r.slot] = r.amount;
        Troops::settle(who->heroArmy);
        if (visit.human)
            refreshMapLocators();
    }
    if (r.train)
        changeTraining(who->heroArmy, r.slot, e.troops[r.slot].tenth, SetPoints);
    if (r.hire)
        enlist(who->id, r.hire);
    if (visit.human && r.ally < 0 && r.done[0]) {
        std::vector<type_dialog_resource> gains;
        for (int i = 0; i < 8 && r.gains[i].kind >= 0; ++i)
            addPicture(gains, r.gains[i].kind, r.gains[i].id);
        // Option 795 uses IF:N for all the ghost's rewards (592), IF:Q
        // for the stash (406) and IF:M for plain messages (658, 728, 962).
        if (r.large)
            showPictures(r.done, gains, false, EightPictures);
        else if (gains.empty())
            tell(r.done);
        else
            askPictures(r.done, gains, NORMAL_DIALOG_DEFAULT, NULL);
    }
    return true;
}

static bool discover(const Listener& listener, hero& who, const type_point& point, bool interactive)
{
    int key = tile(point)*8;
    int kind = read(NightEvents, key)-1;
    if (kind < 0 || kind > 8)
        return false;
    AdventureUse request = {{{0}}};
    SearchParty& e = request.search;
    NightSite& s = e.site;
    s.kind = kind;
    s.resource = read(NightEvents, key+1);
    s.quantity = read(NightEvents, key+2);
    s.unit = read(NightEvents, key+3);
    s.other = read(NightEvents, key+4);
    s.subtype = read(NightEvents, key+5);
    s.variant = read(NightEvents, key+6);
    if (!sampleParty(listener,request,who,point))
        return false;
    int i;
    e.mithril = hasMithril();
    for (i = 0; i < kNumCreatureAndSiegeWeaponTypes; ++i) {
        if (!unitAvailable(i))
            continue;
        const TCreatureTypeTraits& t = akCreatureTypeTraits[i];
        e.fight[i] = t.baseFightValue;
        e.hp[i] = t.hitPoints;
    }
    if (unitAvailable(s.unit)) {
        e.tier = akCreatureTypeTraits[s.unit].level;
        e.value = akCreatureTypeTraits[s.unit].cost[GOLD];
        strncpy(e.names[0], akCreatureTypeTraits[s.unit].m_name, sizeof(e.names[0])-1);
        strncpy(e.names[1], akCreatureTypeTraits[s.unit].m_plural_name, sizeof(e.names[1])-1);
    }
    if (unitAvailable(s.other))
        strncpy(e.names[2], akCreatureTypeTraits[s.other].m_plural_name, sizeof(e.names[2])-1);
    return resolveCards(NightHero(who),listener,point,request,interactive);
}

// The visit ends after the first eligible offer, including an explicit
// refusal. The next hero in the roster gets a fresh view of the map.
bool searchEncounters(const Listener& owner, hero& who, const TurnSearch& path, bool interactive)
{
    if (unsigned(who.playerOwner) >= kNumPlayers || !inside(type_point(who.mapX,who.mapY,who.mapZ)))
        return false;
    Listener listener;
    if (!provides(owner,"followers") || !provider(onAdventureUse,"followers",listener) ||
        owner.generation != listener.generation)
        return false;
    for (int i = 0; i < path.count; ++i) {
        const type_point p(who.mapX+path.dx[i], who.mapY+path.dy[i], who.mapZ);
        if (((p.x==who.mapX && p.y==who.mapY) || freeLand(p)) && discover(listener,who,p,interactive))
            return true;
    }
    return false;
}

// ES_GetAvailAdjacentHexesOfStack: the open hexes around a troop, around both
// halves of a wide one, each once.
//   . .               . . .           @ enemy
//  . @ .             . @ @ .          . possible landing hex
//   . .               . . .
static int landingHexes(const combatManager& battle, const army& target, int* hexes)
{
    int n = 0;
    int places[2] = {target.gridIndex, -1};
    if (target.Is(creatureDoubleWide))
        places[1] = target.gridIndex + target.OffsetToFront();
    for (int i = 0; i < 2 && places[i] >= 0; ++i)
        for (int d = 0; d < 6; ++d) {
            int p = GetAdjacentCellIndexNoArmy(places[i], ECombatDirection(d));
            if (!combatManager::ValidHex(p) || combatManager::InInvisibleColumn(p) ||
                battle.cell[p].HasArmy() || (battle.cell[p].attributes & hexcell::IS_OBSTACLIZED))
                continue;
            int j = 0;
            while (j < n && hexes[j] != p)
                ++j;
            if (j == n)
                hexes[n++] = p;
        }
    return n;
}

static bool mobileTarget(army& other)
{
    return other.numTroops > 0 && unitAvailable(other.armyType) && other.sMonInfo.speed > 0 &&
           combatManager::ValidHex(other.gridIndex) && !other.IsIncapacitated();
}

void snapshotRaid(combatManager& battle, BattleAction& e)
{
    const int side = e.actor.side;
    if (e.battle.placement || !e.actor.count || unsigned(side) >= 2)
        return;
    const hero* owner = battle.Heroes[side];
    if (!owner || unsigned(owner->id) >= kNumHeroes)
        return;
    e.raid.count = assassins(owner->id);
    e.raid.idle = resting(owner->id);
    if (!e.raid.count || e.raid.idle)
        return;
    for (int i = 0; i < battle.numArmies[1-side] && i <= combatManager::MAX_COMBAT_ARMIES; ++i) {
        army& other = battle.Armies[1-side][i];
        if (!mobileTarget(other))
            continue;
        RaidTarget& target = e.raid.targets[i];
        target.generation = stackGeneration(other);
        target.unit = other.armyType;
        target.hex = other.gridIndex;
        target.count = landingHexes(battle, other, target.landings);
    }
}

bool validRaid(combatManager& battle, const BattleAction& e, const RaidOrder& raid)
{
    const int side = e.actor.side;
    if (e.stage != ReadyStack || e.battle.placement || battle.InPlacementPhase ||
        unsigned(side) >= 2 || !e.raid.count || e.raid.idle || !e.actor.count ||
        !unitAvailable(raid.unit) || (akCreatureTypeTraits[raid.unit].attributes & creatureDoubleWide) ||
        raid.low > raid.high || !raid.hp || !raid.single[0] || !raid.plural[0] ||
        (!raid.antiMagic && raid.mastery) || (!raid.leaveEffect && raid.leaveDelay))
        return false;
    const army* stack = resolveStack(e.actor);
    const hero* owner = battle.Heroes[side];
    if (!stack || stack->numTroops != e.actor.count || !owner || owner->id != (side ? e.defender : e.attacker) ||
        assassins(owner->id) != e.raid.count || resting(owner->id))
        return false;
    const RaidTarget& target = e.raid.targets[raid.slot];
    army& other = battle.Armies[1-side][raid.slot];
    if (!target.generation || target.generation != stackGeneration(other) || target.unit != other.armyType ||
        target.hex != other.gridIndex || !mobileTarget(other))
        return false;
    int hexes[12];
    const int n = landingHexes(battle, other, hexes);
    for (int i = 0; i < n; ++i)
        if (hexes[i] == raid.hex)
            return true;
    return false;
}

static void battleLine(combatManager& battle, const char* text)
{
    if (battle.mainWindow)
        battle.mainWindow->combat_message(text, true, false);
}

void launchCombatSample(const char* stem)
{
    const unsigned length = strspn(stem, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-");
    if (!length || length > 8 || stem[length])
        return;
    char sample[13];
    sprintf(sample, "%s.82M", stem);
    launch_sample(sample);
}

// A failed summon costs no turn. Commit the script's side mark before
// attacking so a nested action cannot consume the same opportunity.
void launchRaid(combatManager& battle, const BattleAction& e, const RaidOrder& r, BattleMemory& cells)
{
    int side = e.actor.side;
    army* team = battle.AddArmy(ECombatSide(side), TCreatureType(r.unit), e.raid.count, r.hex, creatureSummoned, 1);
    if (!team || gpCombatManager != &battle || !cells.current())
        return;
    BattleOrigin* origin = battleOrigin(*team);
    if (!origin)
        return;
    const int generation = origin->generation;
    cells.commit();
    const bool visible = !battle.IsQuickCombat();
    if (visible) {
        battleLine(battle, r.appear);
        launchCombatSample(r.sound);
    }
    TCreatureTypeTraits& t = team->sMonInfo;
    t.attributes = creatureSummoned;
    if (r.freeAttack) t.attributes |= creatureFreeAttack;
    if (r.noMorale) t.attributes |= creatureNoMorale;
    if (r.fireImmune) t.attributes |= creatureImmuneToFireSpells;
    t.attackSkill = r.attack;
    t.defenseSkill = r.defense;
    t.hitPoints = team->origHitPoints = r.hp;
    t.damageLowBound = r.low;
    t.damageHighBound = r.high;
    t.speed += r.speed;
    team->residualDamage = 0;
    if (r.noLuck)
        team->takeLuck();
    if (r.antiMagic)
        team->SetSpellInfluence(eSpellAntiMagic, r.antiMagic, TSkillMastery(r.mastery), NULL);
    const char* single = t.m_name;
    const char* plural = t.m_plural_name;
    t.m_name = r.single;
    t.m_plural_name = r.plural;
    origin->temporaryStrike = true;
    team->attack_hex(e.raid.targets[r.slot].hex, false);
    if (gpCombatManager != &battle || stackGeneration(*team) != generation)
        return;
    origin->temporaryStrike = false;
    t.m_name = single;
    t.m_plural_name = plural;
    // Lines 1153-1166. Mark the stack for PowEffect, which still has to
    // remove its spells and make it vanish without leaving a body.
    t.attributes |= creatureSacrificed | creatureGreyColoring;
    team->bAllUnitsKilled = true;
    if (visible) {
        if (r.leaveEffect)
            battle.SpellEffect(TSpellEffectID(r.leaveEffect), team->gridIndex, r.leaveDelay, false);
        battleLine(battle, r.leave);
    }
    team->origNumTroops = 0; // BM:B0 excludes the departing assassins from losses.
    team->numTroops = 0;
    battle.PowEffect(eSpellEffectSacrifice_Slay, 1);
}

// The final reward listener owns the offer. Keep both identities, the
// wallet and the battle attempt live until the same offer is accepted.
bool awardFollowers(const Listener& who, const BattleMemory& cells,
                    const BattleReward& e, const BattleRewardResult& r)
{
    hero* winner = gpGame->GetHero(THeroID(e.winner));
    hero* loser = gpGame->GetHero(THeroID(e.loser));
    if (!winner || !loser || winner->playerOwner != e.wallet.player || loser->playerOwner >= 0 ||
        assassins(e.loser) != e.followers)
        return false;
    bool ransom = false;
    if (r.followers == BattleRewardResultFollowersOffer) {
        NightHero victor(*winner), fallen(*loser);
        int price = r.payment.change[GOLD];
        char amount[24], hint[24];
        sprintf(amount, "%d", price);
        sprintf(hint, "%.23s", r.hints[0]);
        const char* const captions[] = {amount, hint};
        std::vector<type_dialog_resource> pictures;
        addPicture(pictures, GOLD, price);
        addPicture(pictures, RES_MONSTER, r.followerUnit);
        ransom = askPictures(r.prompt, pictures, NORMAL_DIALOG_CHOOSE, captions) == DIALOG_RETURN_CHOICE_1;
        if (!activeListener(who) || !cells.current() || !victor.get() || !fallen.get() ||
            assassins(e.loser) != e.followers || (ransom && !canAdjust(e.wallet, r.payment)))
            return false;
    }
    Store::set(Company, Store::ScopeHero, e.loser, 0);
    if (!ransom)
        enlist(e.winner, e.followers);
    else {
        applyChange(e.wallet, r.payment);
        refreshMapResources();
    }
    return true;
}

} // namespace Era
