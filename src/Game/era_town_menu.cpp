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
#include "font.h"
#include "townmgr.h"
#include "era_ranks.h"
#include "inputmgr.h"
#include "soundmgr.h"
#include "misc.h"
#include "era.h"
#include "era_career.h"
#include "era_calendar.h"
#include "era_classes.h"
#include "era_engineering.h"
#include "era_changes.h"
#include "era_actor.h"
#include "era_demolition.h"
#include "era_dialog.h"
#include "resourcedisplay.h"
#include "era_enhancement.h"
#include "era_research.h"
#include "era_town_menu.h"
#include "recruit.h"
#include "era_window.h"
#include "era_buttons.h"
#include "era_creatures.h"
#include "widget.h"
#include "window.h"
#include "bridge.h"
#include "state.h"

#include <memory>
#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool localOwner(const town& city)
{
    return unsigned(giCurPlayer)<kNumPlayers && city.playerOwner==giCurPlayer &&
           gpGame->IsLocalHuman(giCurPlayer) && !network();
}

// Ask the engine for a single price. Multiplying in the game would wrap
// on a large modded army. An unrepresentable price is never an offer.
static bool quoteStack(UpgradeOffer& offer, TCreatureType from, TCreatureType to, int count)
{
    if (count <= 0 || !unitAvailable(from) || !unitAvailable(to) || from == to)
        return false;
    i32 cost[NUM_RESOURCES];
    get_upgrade_cost(from, to, 1, cost);
    for (int i = 0; i < NUM_RESOURCES; ++i) {
        if (cost[i] < 0 || cost[i] > INT_MAX / count)
            return false;
    }
    offer.source = from;
    offer.target = to;
    offer.count = count;
    for (int j = 0; j < NUM_RESOURCES; ++j)
        offer.price[j] = cost[j] * count;
    return true;
}

static bool showPrice(TCreatureType from, TCreatureType to, int count)
{
    if (!handles(onScreenHint))
        return false;
    ScreenHint hint = {HintUpgrade};
    hint.screen = TownScreen;
    hint.player = giCurPlayer;
    hint.enhancements = enhancements();
    if (!snapshotWallet(hint.wallet, giCurPlayer) || !quoteStack(hint.offer, from, to, count))
        return false;
    strncpy(hint.before, GetArmyName(from, count), sizeof(hint.before) - 1);
    strncpy(hint.after, GetArmyName(to, count), sizeof(hint.after) - 1);
    const std::string text = screenHint(hint);
    if (text.empty())
        return false;
    townHint(text.c_str());
    return true;
}

// gem_scripts.erm 395-418. CM:I reads the item of the last town mouse
// event. Pressing A on the bottom background excludes later stack hovers.
static const heroWindow* s_upgradePanel;
static int s_upgradeOrigin;
static bool s_upgradeShown;

void closeUpgradeHint()
{
    s_upgradePanel=NULL;
    s_upgradeOrigin=0;
    s_upgradeShown=false;
}

// Lines 421-446 also quote upgrades the town cannot perform yet.
static void upgradeHint(town& city,int widget)
{
    typedef TTownScreenWindow TownPanelIds;
    const bool guest = widget >= TownPanelIds::HERO_ARMY_0_SELECTOR_ID && widget <= TownPanelIds::HERO_ARMY_6_SELECTOR_ID;
    const int first = guest ? TownPanelIds::HERO_ARMY_0_SELECTOR_ID : TownPanelIds::TOWN_GARRISON_0_SELECTOR_ID;
    if (widget < first || widget > first + 6 || (guest && unsigned(city.occupyingHero) >= kNumHeroes))
        return;
    armyGroup& group = guest ? gpGame->GetHero(city.occupyingHero)->heroArmy : city.defenders();
    const int slot = widget - first, count = group.numTroops[slot];
    const TCreatureType from=group.armies[slot];
    if (count<=0 || !unitAvailable(from))
        return;
    // gem_scripts.erm 432,442 calls FOH_UpgradeTo even when option 174 is off.
    const TCreatureType to=TCreatureType(upgradedMonster(from,UpgradedCreatureType(from),false));
    if (!unitAvailable(to) || to==from)
        return;
    if (showPrice(from, to, count))
        s_upgradeShown = true;
}

void upgradeKey(town& city,const heroWindow* panel,int widget,bool down)
{
    if (down) {
        if (!handles(onScreenHint))
            return;
        s_upgradePanel=panel;
        s_upgradeOrigin=widget;
        upgradeHint(city,widget);
    } else if (s_upgradeOrigin) {
        if (s_upgradePanel==panel && s_upgradeShown) {
            townHint("");
            s_upgradeShown=false;
        }
        s_upgradePanel=NULL;
        s_upgradeOrigin=0;
    }
}

void upgradeHover(town& city,int widget)
{
    if (s_upgradeOrigin && s_upgradeOrigin!=TTownScreenWindow::TOWN_BOTTOM_ID)
        upgradeHint(city,widget);
}

// Lines 448-463: the same line as long as the window of a creature is open that
// can be upgraded in the town.
UpgradeLine::UpgradeLine(const town* city,int from,int to,int count) : m_shown(false)
{
    if (!city || !unitAvailable(to) || !gpTownManager || gpTownManager->currTown!=city)
        return;
    m_shown = showPrice(TCreatureType(from), TCreatureType(to), count);
    if (m_shown)
        s_upgradeShown = true;
}

UpgradeLine::~UpgradeLine()
{
    if (m_shown) {
        s_upgradeShown=false;
        townHint("");
    }
}

// A stack belongs to its city or hero, never to the last player to visit.
// Garrison slots occupy 0..6 and the visitor's army occupies 7..13.
static armyGroup* roster(town& city, bool guest)
{
    const THeroID id = guest ? city.occupyingHero : city.garrisonHero;
    if (id == eHeroNone)
        return guest ? NULL : &city.get_army();
    if (unsigned(id) >= kNumHeroes)
        return NULL;
    hero* owner = gpGame->GetHero(id);
    return owner && owner->playerOwner == giCurPlayer ? &owner->heroArmy : NULL;
}

bool townOffers(town& city, UpgradeQuote& quote)
{
    memset(&quote, 0, sizeof(quote));
    quote.wallet.player = -1;
    if (!localOwner(city) || !snapshotWallet(quote.wallet, giCurPlayer))
        return false;
    quote.town = city.id;
    quote.guest = city.occupyingHero;
    quote.governor = city.garrisonHero;
    for (int i = 0; i < 14; ++i) {
        UpgradeOffer& offer = quote.units[i];
        offer.source = offer.target = -1;
        armyGroup* group = roster(city, i >= 7);
        if (!group || group->numTroops[i % 7] <= 0)
            continue;
        const TCreatureType from = group->armies[i % 7];
        if (!unitAvailable(from))
            continue;
        offer.source = from;
        // The creature window, A-click and button use the same dwelling,
        // disabled-upgrade and option 174 rules for actual purchases.
        quoteStack(offer, from, TCreatureType(upgradeTarget(&city, NULL, from)), group->numTroops[i % 7]);
    }
    return true;
}

static bool selectedRole(const ScreenCommand& e, int i)
{
    switch (e.role) {
    case TargetButton: return e.button[0] != 0;
    case TargetGarrison: return i < 7;
    case TargetVisitor: return i >= 7;
    case TargetGarrisonSlot: return unsigned(e.slot) < 7 && i == e.slot;
    case TargetVisitorSlot: return unsigned(e.slot) < 7 && i == 7 + e.slot;
    default: return false;
    }
}

// The script chooses whole stacks. The host derives every price and
// replacement from this town and checks the same offer after a dialog.
bool upgradePayment(const ScreenCommand& e, const ScreenCommandResult& r, ResourceDelta& payment)
{
    if (e.screen != TownScreen || e.upgrades.wallet.player != giCurPlayer ||
        r.prompt.kind != (e.role == TargetButton ? PromptQuestion : PromptNone))
        return false;
    bool any = false;
    for (int i = 0; i < 14; ++i) {
        if (!r.selected[i])
            continue;
        const UpgradeOffer& offer = e.upgrades.units[i];
        if (!selectedRole(e, i) || offer.count <= 0 || !unitAvailable(offer.target))
            return false;
        any = true;
        for (int j = 0; j < NUM_RESOURCES; ++j) {
            if (offer.price[j] > INT_MAX + payment.change[j])
                return false;
            payment.change[j] -= offer.price[j];
        }
    }
    return any && canAdjust(e.upgrades.wallet, payment);
}

// A modal answer belongs to this player, map, town and parent window.
// The caller also obtains its visitor, rows or prices afresh.
class TownView {
    const town* m_city;
    const int m_player;
    const int m_id, m_faction, m_visitor, m_garrison;
    const int m_turn;
    const MemoryActor m_actor;
    const heroWindow* m_window;
public:
    TownView(const town& city) : m_city(&city), m_player(giCurPlayer),
        m_id(city.id), m_faction(city.townType), m_visitor(city.occupyingHero), m_garrison(city.garrisonHero),
        m_turn(gpGame->get_current_turn()), m_actor(MemoryActor::forPlayer(m_player)),
        m_window(gpWindowManager ? gpWindowManager->lastActive : NULL) {}
    bool current() const
    {
        return m_actor.current() && giCurPlayer == m_player && gpGame->get_current_turn() == m_turn &&
               gpTownManager && gpTownManager->currTown == m_city && localOwner(*m_city) &&
               m_city->id == m_id && m_city->townType == m_faction &&
               m_city->occupyingHero == m_visitor && m_city->garrisonHero == m_garrison &&
               (gpWindowManager ? gpWindowManager->lastActive : NULL) == m_window;
    }
};

bool upgradeUnits(town& city, const Listener& who, const ScreenCommand& e, const ScreenCommandResult& r)
{
    ResourceDelta payment = {0};
    if (!localOwner(city) || !upgradePayment(e, r, payment))
        return false;
    const bool ask = r.prompt.kind == PromptQuestion;
    if (ask) {
        const TownView before(city);
        if (!before.current() || e.player != giCurPlayer)
            return false;
        if (showPrompt(r.prompt) != 1 || !activeListener(who) || !before.current())
            return true;
    }
    UpgradeQuote current;
    if (!townOffers(city, current) || memcmp(&current, &e.upgrades, sizeof(current)) ||
        !canAdjust(current.wallet, payment))
        return ask;
    applyChange(current.wallet, payment);
    for (int i = 0; i < 14; ++i) {
        if (!r.selected[i])
            continue;
        armyGroup& group = *roster(city, i >= 7);
        syncRanks(group);
        group.armies[i % 7] = TCreatureType(current.units[i].target);
        syncRanks(group);
    }
    return true;
}

// Window 500, gem_town_menu.erm: rows of a picture with a text. Rows that find
// no room are reached with the scroll bar, one row a step. The numbers are the
// original's.
//
//    +-----------------------------+
//    | [picture]  text         [^] |   32 to 320: rows, 16 pixels apart
//    |                         | | |
//    | [picture]  text         [#] |   handle, 48 to 304
//    |                         [v] |
//    | hint                 [exit] |
//    +-----------------------------+
class TownRows : public WindowDriver {
    enum { FirstPicture=10, Rows=12, FirstText=30, Handle=52, Track=53, Up=60, Down=62, Exit=30722,
           Room=288, Gap=16, Top=32, TrackTop=48, TrackHeight=256, HandleHeight=16 };
    const TownOptions& m_menu;
    int m_first;
    int m_last;
    int m_handle;
    int m_pressed;

    // The row at the top when the last one is at the bottom.
    int lastFirst() const
    {
        int room=Room;
        for (int i=int(m_menu.size())-1;i>=0;--i) {
            if (int(m_menu.size())-i>Rows)
                return i+1;
            room-=m_menu[i].height+Gap;
            if (room+Gap<0)
                return i+1;
        }
        return 0;
    }

    void draw(WindowResult& r) const
    {
        int room=Room,y=Top,shown=0;
        for (int i=m_first;i<int(m_menu.size()) && shown<Rows;++i) {
            const TownOption& row=m_menu[i];
            room-=row.height+Gap;
            if (room+Gap<0)
                break;
            const int picture=FirstPicture+shown;
            const int text=FirstText+shown;
            // Rows coming back into view must accept the new sprite and
            // label before they can be filled (gem_town_menu.erm 289).
            setVisible(r,picture,true);
            setVisible(r,text,true);
            change(r,WindowChangeSprite,picture,0,row.sprite.c_str());
            setPlace(r,picture,15,y,row.width,row.height);
            setPlace(r,text,row.width+30,y,m_last ? 120 : 128,row.height);
            setText(r,text,row.caption.c_str());
            setHint(r,picture,row.hint.c_str());
            setHint(r,text,row.hint.c_str());
            y+=row.height+Gap;
            ++shown;
        }
        for (;shown<Rows;++shown) {
            setVisible(r,FirstPicture+shown,false);
            setVisible(r,FirstText+shown,false);
        }
    }

    void scroll(WindowResult& r,int by)
    {
        const int to=limit(0,m_first+by,m_last);
        if (to==m_first)
            return;
        m_first=to;
        const int way=TrackHeight-HandleHeight;
        const int rest=way%m_last;
        m_handle=limit(TrackTop,TrackTop+way/m_last*m_first+(m_first>=rest ? rest : m_first-1),Room);
        change(r,WindowChangeY,Handle,m_handle);
        draw(r);
    }

    void pull(WindowResult& r,int mouseY)
    {
        const int off=limit(TrackTop,mouseY,304)-m_handle;
        if (off>4)
            scroll(r,1);
        else if (off<-4)
            scroll(r,-1);
    }

public:
    int chosen;

    TownRows(const TownOptions& menu) : m_menu(menu),m_first(0),m_handle(TrackTop),m_pressed(0),chosen(-1)
    {
        m_last=lastFirst();
    }

    virtual void answer(const Window& e,WindowResult& r)
    {
        const int row=e.item>=FirstText ? e.item-FirstText : e.item-FirstPicture;
        const bool onRow=((e.item>=FirstText && e.item<FirstText+Rows) ||
            (e.item>=FirstPicture && e.item<FirstPicture+Rows)) && m_first+row<int(m_menu.size());
        switch (e.action) {
        case WindowActionOpen:
            change(r,WindowChangeHotkey,Exit,KEYCODE_ESCAPE);
            if (!m_last) {
                setVisible(r,Handle,false);
                setVisible(r,Track,false);
                setVisible(r,Up,false);
                setVisible(r,Down,false);
            }
            draw(r);
            break;
        case WindowActionPress:
            m_pressed=onRow || e.item==Handle || e.item==Track ? e.item : 0;
            if (e.item==Track)
                pull(r,e.y);
            break;
        case WindowActionMove:
            if (m_pressed==Handle || m_pressed==Track)
                pull(r,e.y);
            break;
        case WindowActionWheel:
            if (!m_pressed)
                scroll(r,-e.steps);
            break;
        case WindowActionRight:
            if (onRow) {
                r.box.kind=BoxPopup;
                strcpy(r.box.text,m_menu[m_first+row].help.c_str());
            }
            break;
        case WindowActionOutside:
            m_pressed=0;
            r.close=WindowCloseCancel;
            break;
        case WindowActionRelease: {
            // A widget can report its own id even on release outside its
            // bounds. End every drag, but only accept a click on the row.
            const int pressed=m_pressed;
            m_pressed=0;
            if (pressed && pressed!=e.item)
                break;
            if (e.item==Up || e.item==Down)
                scroll(r,e.item==Up ? -1 : 1);
            else if (e.item==Exit)
                r.close=WindowCloseCancel;
            else if (onRow) {
                const widget* target=window ? window->GetWidget(e.item) : NULL;
                // button::Main tracks the press and drag internally. The
                // parent receives only the final WIDGET_DESELECT. A text
                // or icon widget sends both halves of the gesture.
                if (!target || (!pressed && target->style!=widget::BUTTON))
                    break;
                if (e.x<target->x || e.x>=target->x+target->width ||
                    e.y<target->y || e.y>=target->y+target->height)
                    break;
                chosen=m_first+row;
                r.close=WindowCloseAccept;
            }
            break;
        }
        }
    }
};

static void describeTown(const town& city,TownContext& out)
{
    out.town=city.id;
    out.faction=city.townType;
    out.visiting=city.occupyingHero;
    out.garrison=city.garrisonHero;
    out.options=enhancements();
}

bool snapshotTownCommand(TownCommand& e, const town& city, int player, const hero* leader)
{
    if (!snapshotWallet(e.wallet,player))
        return false;
    describeTown(city,e.city);
    e.demolition=demolition();
    for (int i=0; i<=DWELLING_6_UPG_ID; ++i)
        e.built[i]=city.HasBuilding(i,false);
    if (leader) {
        if (unsigned(leader->id)>=kNumHeroes || leader->playerOwner!=player ||
            unsigned(leader->hero_class)>=kNumHeroClasses)
            return false;
        memset(&e.leader,0,sizeof(e.leader));
        adventurer(leader,e.leader);
        engineering(leader,e.plan);
    }
    return true;
}

static bool rowsOf(const town& city,TownContext& context,TownOptions& rows)
{
    if (!handles(onScreenControls) || !handles(onTownCommand) || !localOwner(city))
        return false;
    describeTown(city,context);
    rows=townOptions(context);
    return !rows.empty();
}

// The original counts the rows whenever the town is drawn and hides the button
// of an empty menu.
void showTownButtons(town& city,heroWindow* window)
{
    TownOptions rows;
    TownContext context;
    showMenuButtons(window,rowsOf(city,context,rows));
}

int chooseTownRow(const TownOptions& rows)
{
    TownRows driver(rows);
    WindowState state;
    state.player=giCurPlayer;
    return showWindow(WindowKindTown,state,&driver) ? driver.chosen : -1;
}

// A building order can spend only a worn artifact belonging to the
// current town owner. The two heroes retain their physical slot numbers.
static void townEquipment(int id, int* body)
{
    const hero* h=unsigned(id)<kNumHeroes ? gpGame->GetHero(THeroID(id)) : NULL;
    for (int i=0; i<kNumArtifactSlots; ++i) {
        body[i]=-1;
        if (!h || h->id!=id || h->playerOwner!=giCurPlayer ||
            (i>=eArtifactSlotWarMachine1 && i<=eArtifactSlotSpellbook))
            continue;
        const int item=h->get_artifact(TArtifactSlot(i)).type;
        if (item>=7 && item<kNumArtifactTypes)
            body[i]=item;
    }
}

static void townWorks(const town& city, TownWorks& out)
{
    // An included dwelling counts as built. A prerequisite can be
    // legal without being present on the panorama yet.
    for (int i=0; i<MAX_BUILDING_TYPE; ++i)
        out.available[i]=!city.HasBuilding(i,true) && city.can_ever_build(type_building_id(i));
    townEquipment(city.garrisonHero,out.garrison);
    townEquipment(city.occupyingHero,out.visitor);
}

bool constructionRequested(const TownCommandResult& r)
{
    const TownConstruction empty={0};
    return memcmp(&r.construction,&empty,sizeof(empty))!=0;
}

static bool validConstruction(const TownCommand& e, const TownCommandResult& r)
{
    const TownConstruction& plan=r.construction;
    const CommanderOffer empty={0};
    if (!plan.count || !plan.payer || r.resumeDemolition || r.view.count || r.view.box.kind ||
        r.upgrade.rank || r.upgrade.index || r.upgrade.expected || memcmp(&r.offer,&empty,sizeof(empty)))
        return false;
    for (int i=0; i<=NUM_RESOURCES; ++i)
        if (r.payment.change[i])
            return false;
    const int item=plan.payer==TownPayerVisitor ? e.works.visitor[plan.slot] : e.works.garrison[plan.slot];
    const Prompt& p=plan.prompt;
    if (item<7 || p.kind!=PromptQuestion || p.count!=1 || !validPrompt(p) ||
        p.pictures[0].kind!=RES_ARTIFACT || p.pictures[0].number!=item)
        return false;
    for (int b=0; b<4; ++b) {
        const int id=plan.buildings[b];
        if (b>=plan.count) {
            if (id)
                return false;
            continue;
        }
        if (!e.works.available[id])
            return false;
        for (int j=0; j<b; ++j)
            if (id==plan.buildings[j])
                return false;
    }
    return true;
}

static bool buildOrder(town& city, const TownCommand& e, const TownConstruction& plan, const Listener& listener)
{
    const TownView opened(city);
    const int id=plan.payer==TownPayerVisitor ? e.city.visiting : e.city.garrison;
    const MemoryActor payer=MemoryActor::forHero(id,giCurPlayer);
    if (!opened.current() || !payer.current())
        return false;
    const bool accepted=showPrompt(plan.prompt)==1;
    // Do not hand a stale click to the normal building window.
    if (!opened.current() || !payer.current() || !activeListener(listener))
        return true;
    if (!accepted)
        return false;
    TownWorks now={{0}};
    townWorks(city,now);
    if (memcmp(&now,&e.works,sizeof(now)))
        return true;
    hero* who=gpGame->GetHero(THeroID(id));
    const TArtifactSlot slot=TArtifactSlot(plan.slot);
    // The full order and its exact payer were checked above. Pay before
    // opening any building dialogs, so the medal cannot fund a second order.
    who->remove_artifact(slot);
    for (int i=0; i<plan.count; ++i) {
        if (!opened.current() || !payer.current() || !activeListener(listener))
            return true;
        gpTownManager->BuildObj(plan.buildings[i]);
    }
    return true;
}

// A listener owns its panel until it closes. Ask again for the state of
// the town and visitor on every step, in particular after modal dialogs.
class TownPanel : public WindowDriver {
    enum { Start, Input, Purchased, Closed };
    enum { Pass, Panel, Market };
    town& m_city;
    TownCommand& m_event;
    std::auto_ptr<TownCommandResult> m_result;
    Listener m_listener;

    bool tell(int step)
    {
        TownCommand& e=m_event;
        if (!localOwner(m_city) || m_city.id!=e.city.town || m_city.occupyingHero!=e.city.visiting)
            return false;
        const hero* visitor=NULL;
        if (e.origin!=TownSourceActivate && unsigned(e.city.visiting)<kNumHeroes) {
            visitor=gpGame->GetHero(THeroID(e.city.visiting));
            if (!visitor || visitor->id!=e.city.visiting)
                return false;
        }
        if (!snapshotTownCommand(e,m_city,giCurPlayer,visitor))
            return false;
        if (e.origin==TownSourceActivate)
            townWorks(m_city,e.works);
        e.step=step;
        TownCommandResult& r=*m_result;
        memset(&r,0,sizeof(r));
        beginBox(r.view.box,BoxNone,"");
        memcpy(r.view.values,e.input.values,sizeof(r.view.values));
        if (!emitOne(m_listener,e,r))
            return false;
        if (e.origin==TownSourceActivate && step==Start && r.action==TownResponseConstruct) {
            if (validConstruction(e,r))
                return true;
            rejectRequest(m_listener,"invalid town construction order");
            return false;
        }
        if (constructionRequested(r) || (e.origin==TownSourceActivate && r.action!=Pass) ||
            r.offer.operation || r.offer.prompt.kind ||
            (r.resumeDemolition && (step!=Closed || e.origin!=1 || !e.demolition || r.action!=Pass)) ||
            (r.action!=Pass && r.action!=Panel && !(step==Start && r.action==Market))) {
            rejectRequest(m_listener,"inconsistent town command");
            return false;
        }
        return true;
    }

    bool purchase()
    {
        const TownCommand& e=m_event;
        const TownCommandResult& r=*m_result;
        const EngineeringChange& edit=r.upgrade;
        if (unsigned(e.city.visiting)>=kNumHeroes || !advancedClasses() ||
            !canUpgrade(e.plan,edit) ||
            !canAdjust(e.wallet,r.payment))
            return false;
        for (int i=0; i<=NUM_RESOURCES; ++i)
            if (r.payment.change[i]>0)
                return false;
        applyChange(e.wallet,r.payment);
        setCareerValue(e.city.visiting,MachineUpgrades+edit.index,edit.rank);
        if (gpTownManager && gpTownManager->currTown==&m_city && gpTownManager->townBank)
            gpTownManager->townBank->Update(true,true);
        return true;
    }

    // The simple workshop sends the same selections as the illustrated
    // panel. Each quote uses current stock and the visitor's actual gear.
    bool stepWorkshop(WindowState& state,int action,int item)
    {
        Window& input=m_event.input;
        input.window=WindowKindWorkshop;
        input.player=state.player;
        input.subject=state.subject;
        input.action=action;
        input.item=item;
        memcpy(input.values,state.values,sizeof(input.values));
        if (!tell(Input))
            return false;
        if (m_result->upgrade.rank && (!purchase() || !tell(Purchased)))
            return false;
        memcpy(state.values,m_result->view.values,sizeof(state.values));
        return true;
    }

    const char* workshopText(int id) const
    {
        const WindowResult& view=m_result->view;
        for (int i=0; i<view.count; ++i)
            if (view.changes[i].op==WindowChangeText && view.changes[i].item==id)
                return view.changes[i].text;
        return "";
    }

    bool plainWorkshop(WindowState& state)
    {
        const TownView opened(m_city);
        while (opened.current() && activeListener(m_listener)) {
            if (!stepWorkshop(state,WindowActionOpen,0))
                return false;
            const char* choices[6];
            for (int i=0; i<6; ++i)
                choices[i]=workshopText(23+i);
            const int page=askRadio(workshopText(51),choices,6,5);
            if (!opened.current() || !activeListener(m_listener))
                return false;
            if (page<0 || page>3)
                return stepWorkshop(state,WindowActionRelease,page==4 ? 104 : 30720);
            for (;;) {
                if (!stepWorkshop(state,WindowActionRelease,100+page))
                    return false;
                const char* rows[4];
                std::string labels[3];
                for (int j=0; j<3; ++j) {
                    labels[j]=std::string(workshopText(4+j))+"  "+workshopText(10+j);
                    rows[j]=labels[j].c_str();
                }
                rows[3]="Back";
                const int choice=askRadio("Select an upgrade",rows,4,3);
                if (!opened.current() || !activeListener(m_listener))
                    return false;
                if (choice<0 || choice>2)
                    break;
                if (!stepWorkshop(state,WindowActionRight,1+choice))
                    return false;
                std::string effect=m_result->view.box.text;
                if (!stepWorkshop(state,WindowActionPress,1+choice))
                    return false;
                std::string offer=std::string(workshopText(42))+"  "+workshopText(48)+"\n"+effect+
                    "\n\n"+workshopText(40)+"\n"+workshopText(44)+"\n\n"+workshopText(49);
                if (m_result->view.values[2]<0)
                    return false;
                NormalDialog(offer.c_str(),NORMAL_DIALOG_YESNO);
                if (!opened.current() || !activeListener(m_listener))
                    return false;
                if (gpWindowManager->dialogReturn==DIALOG_RETURN_ACCEPT) {
                    if (!stepWorkshop(state,WindowActionRelease,30722))
                        return false;
                    if (m_result->view.box.text[0])
                        NormalDialog(m_result->view.box.text,NORMAL_DIALOG_DEFAULT);
                    if (!opened.current() || !activeListener(m_listener))
                        return false;
                }
            }
        }
        return false;
    }

public:
    TownPanel(town& city,TownCommand& e) : m_city(city),m_event(e),m_result(new TownCommandResult) {}

    virtual void answer(const Window& e,WindowResult& r)
    {
        m_event.input=e;
        r.close=WindowCloseCancel;
        if (!tell(Input))
            return;
        if (m_result->upgrade.rank) {
            if (!purchase()) {
                rejectRequest(m_listener,"invalid town purchase");
                return;
            }
            if (!tell(Purchased))
                return;
        }
        r=m_result->view;
    }

    bool run(const ButtonOwner* owner=NULL,bool* resume=NULL)
    {
        TownCommand& e=m_event;
        if (!firstListener(onTownCommand,m_listener))
            return false;
        const int keys=gpInputManager ? gpInputManager->GetCurrQuals() : 0;
        e.input.shift=(keys & MESSAGE_MODIFIER_SHIFT)!=0;
        e.input.ctrl=(keys & MESSAGE_MODIFIER_CONTROL)!=0;
        e.input.alt=(keys & MESSAGE_MODIFIER_ALT)!=0;
        strcpy(e.skillSheet,skillSheet("secskill.def"));
        do {
            if (owner && (owner->module!=m_listener.module || owner->generation!=m_listener.generation))
                continue;
            if (!tell(Start) || m_result->action==Pass)
                continue;
            if (m_result->action==TownResponseConstruct)
                return buildOrder(m_city,e,m_result->construction,m_listener);
            if (m_result->action==Market) {
                const bool handled=timeMarket(m_city);
                if (handled && e.origin==1 && gpTownManager && gpTownManager->currTown==&m_city &&
                    gpTownManager->townWindow)
                    gpTownManager->ResetStrips();
                return handled;
            }
            WindowState state;
            state.player=giCurPlayer;
            state.subject=e.city.visiting;
            if (unsigned(state.subject)<kNumHeroes)
                state.name=gpGame->GetHero(THeroID(state.subject))->name;
            WindowResult& view=m_result->view;
            bool again;
            do {
                const int kind=view.next;
                const bool illustrated=haveWindow(kind);
                if (!illustrated && kind!=WindowKindWorkshop)
                    return false;
                memcpy(state.values,view.values,sizeof(state.values));
                if (view.sound[0])
                    launch_sample(view.sound);
                const bool accepted=illustrated ? showWindow(kind,state,this) : plainWorkshop(state);
                if (!illustrated && !accepted)
                    return true;
                memcpy(e.input.values,state.values,sizeof(state.values));
                if (!tell(Closed))
                    break;
                if (resume)
                    *resume=m_result->resumeDemolition;
                again=accepted && m_result->action==Panel;
                if (!again && view.sound[0])
                    launch_sample(view.sound);
            } while (again);
            if (gpTownManager && gpTownManager->currTown==&m_city)
                refreshTown();
            return true;
        } while (nextListener(m_listener));
        return false;
    }
};

bool activateBuilding(town& city,int building)
{
    if (unsigned(building)>=MAX_BUILDING_TYPE || unsigned(city.townType)>=kNumTownTypes ||
        !handles(onTownCommand) || !localOwner(city))
        return false;
    const TownView opened(city);
    if (!opened.current())
        return false;
    TownCommand e={{0}};
    describeTown(city,e.city);
    e.origin=TownSourceActivate;
    e.building=building;
    if (!TownPanel(city,e).run())
        return false;
    if (opened.current() && gpTownManager->townWindow)
        gpTownManager->RedrawTownScreen();
    return true;
}

bool buildingCommand(town& city,int building,bool* resumeDemolition)
{
    if (resumeDemolition)
        *resumeDemolition=false;
    const bool guild=unsigned(building)<=MAGE_GUILD5_ID && handles(onScreenCommand);
    if (unsigned(building)>DWELLING_6_UPG_ID || (!guild && !handles(onTownCommand)))
        return false;
    const TownView before(city);
    // Inspect the guild before offering the same click to the workshop.
    // The second listener must see the hero's remaining mana and movement.
    const bool inspected=guild && inspectGuild(city);
    if (inspected && !before.current())
        return true;
    if (handles(onTownCommand) && localOwner(city)) {
        TownCommand e={{0}};
        describeTown(city,e.city);
        e.origin=1;
        e.building=building;
        bool resume=false;
        if (TownPanel(city,e).run(NULL,&resume)) {
            if (resumeDemolition && resume && before.current())
                *resumeDemolition=true;
            return true;
        }
    }
    return inspected && !demolition();
}

bool townMenu(town& city,bool keyboard)
{
    TownOptions rows;
    TownCommand cmd={{0}};
    if (!rowsOf(city,cmd.city,rows))
        return false;
    const TownView before(city);
    if (!before.current())
        return false;
    // gem_town_menu.erm 82-87 supplies the click for the hotkey.
    if (keyboard)
        launch_sample("button.wav");
    const int choice=chooseTownRow(rows);
    if (unsigned(choice)>=rows.size() || !before.current())
        return true;
    // A row may disappear or change hands while its sheet is open.
    // Never redirect a click to a different visitor, row or listener.
    TownOptions fresh;
    TownContext now;
    if (!rowsOf(city,now,fresh) || unsigned(choice)>=fresh.size() ||
        now.town!=cmd.city.town || now.visiting!=cmd.city.visiting ||
        now.garrison!=cmd.city.garrison || now.faction!=cmd.city.faction ||
        now.options!=cmd.city.options)
        return true;
    const TownOption& selected=rows[choice];
    const TownOption& live=fresh[choice];
    if (live.name!=selected.name || live.module!=selected.module ||
        live.generation!=selected.generation || live.caption!=selected.caption ||
        live.sprite!=selected.sprite)
        return true;
    strcpy(cmd.key,selected.name.c_str());
    cmd.building=-1;
    TownPanel(city,cmd).run(&selected);
    return true;
}
}
