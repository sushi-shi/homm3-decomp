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
#include "inputmgr.h"
#include "soundmgr.h"
#include "misc.h"
#include "era.h"
#include "era_none.h"
#include "era_calendar.h"
#include "era_classes.h"
#include "era_changes.h"
#include "era_actor.h"
#include "era_dialog.h"
#include "resourcedisplay.h"
#include "era_town_menu.h"
#include "recruit.h"
#include "era_window.h"
#include "era_buttons.h"
#include "era_creatures.h"
#include "widget.h"
#include "window.h"
#include "era_hooks.h"
#include "bridge.h"
#include "state.h"

#include <stdio.h>
#include <limits.h>
#include <string.h>

namespace Era {

static bool localOwner(const town& city)
{
    return unsigned(giCurPlayer)<kNumPlayers && city.playerOwner==giCurPlayer &&
           gpGame->IsLocalHuman(giCurPlayer) && !network();
}

// The rules write the line about training these troops into better ones.
static bool showPrice(const town& city, TCreatureType from, int count)
{
    char text[768] = "";
    ScreenPlace at(TownScreen, TargetTraining);
    at.where = &city;
    at.id = from;
    at.amount = count;
    if (!describing(at, false, text, sizeof(text)) || !*text)
        return false;
    townHint(text);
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
    s_upgradeOrigin=NoItem;
    s_upgradeShown=false;
}

// Lines 421-446 also quote upgrades the town cannot perform yet.
static void upgradeHint(town& city,int widget)
{
    typedef TTownScreenWindow TownPanelIds;
    const bool guest = widget >= TownPanelIds::HERO_ARMY_0_SELECTOR_ID && widget <= TownPanelIds::HERO_ARMY_6_SELECTOR_ID;
    const int first = guest ? TownPanelIds::HERO_ARMY_0_SELECTOR_ID : TownPanelIds::TOWN_GARRISON_0_SELECTOR_ID;
    if (widget < first || widget > first + (armyGroup::ARMY_GROUP_SLOT_COUNT - 1) ||
        (guest && unsigned(city.occupyingHero) >= kNumHeroes))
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
    if (showPrice(city, from, count))
        s_upgradeShown = true;
}

void upgradeKey(town& city,const heroWindow* panel,int widget,bool down)
{
    if (down) {
        if (!handles(onDescribing))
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
        s_upgradeOrigin=NoItem;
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
    m_shown = showPrice(*city, TCreatureType(from), count);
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
        const int off=limit(TrackTop,mouseY,TrackTop+TrackHeight)-m_handle;
        if (off>4)
            scroll(r,1);
        else if (off<-4)
            scroll(r,-1);
    }

public:
    int chosen;

    TownRows(const TownOptions& menu) : m_menu(menu),m_first(0),m_handle(TrackTop),m_pressed(NoItem),chosen(NoRow)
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
            m_pressed=onRow || e.item==Handle || e.item==Track ? e.item : NoItem;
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
            m_pressed=NoItem;
            r.close=WindowCloseCancel;
            break;
        case WindowActionRelease: {
            // A widget can report its own id even on release outside its
            // bounds. End every drag, but only accept a click on the row.
            const int pressed=m_pressed;
            m_pressed=NoItem;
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

static bool rowsOf(const town& city,TownOptions& rows)
{
    if (!handles(onScreenOpened) || !localOwner(city))
        return false;
    rows=townOptions(city);
    return !rows.empty();
}

// The original counts the rows whenever the town is drawn and hides the button
// of an empty menu.
void showTownButtons(town& city,heroWindow* window)
{
    TownOptions rows;
    showMenuButtons(window,rowsOf(city,rows));
}

int chooseTownRow(const TownOptions& rows)
{
    TownRows driver(rows);
    WindowState state;
    state.player=giCurPlayer;
    return showWindow(WindowKindTown,state, driver) ? driver.chosen : NoRow;
}

bool townMenu(town& city,bool keyboard)
{
    TownOptions rows;
    if (!rowsOf(city,rows))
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
    if (!rowsOf(city,fresh) || unsigned(choice)>=fresh.size())
        return true;
    const TownOption& selected=rows[choice];
    const TownOption& live=fresh[choice];
    if (live.name!=selected.name || live.module!=selected.module ||
        live.generation!=selected.generation || live.caption!=selected.caption ||
        live.sprite!=selected.sprite)
        return true;
    // `Clicked` names the row as its button. Rules open a window of their own.
    ScreenPlace at(TownMenuScreen,TargetButton);
    at.button=selected.name.c_str();
    at.where=&city;
    at.who=unsigned(city.occupyingHero)<kNumHeroes ? gpGame->GetHero(THeroID(city.occupyingHero)) : NULL;
    if (clicked(at,false,gpInputManager ? gpInputManager->GetCurrQuals() : 0,NULL) &&
        gpTownManager && gpTownManager->currTown==&city) {
        gpTownManager->townBank->Update(true,true);
        refreshTown();
    }
    return true;
}
}
