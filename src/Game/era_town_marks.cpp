#include "includes.h"
#include "adventuremapwindow.h"
#include "advmgr.h"
#include "castle.h"
#include "csprite.h"
#include "game.h"
#include "iconwdgt.h"
#include "kb.h"
#include "overview.h"
#include "town.h"
#include "townmgr.h"
#include "townmgr_globals.h"
#include "widget.h"
#include "winmgr.h"
#include "era.h"
#include "era_choices.h"
#include "era_repairs.h"
#include "era_town_marks.h"

namespace Era {
namespace {

// The frames of tpthchk.def, which marks the buildings in the hall as well.
enum { MarkDone = 0, MarkPoor = 2, NoMark = -1 };
// Marks use their own ids in each window, outside all army and recruit rows.
enum { FirstMark = 30000, ScreenRows = 3, OverviewRows = 4 };

// 0x1000A190. No mark on a town that has built today or that can build at once.
int townMark(int id)
{
    if (id < 0 || id >= gpGame->townPool.size())
        return NoMark;
    const town& place = gpGame->townPool[id];
    if (place.builtThisTurn)
        return NoMark;
    int mark = MarkDone;
    for (int i = 0; i < MAX_BUILDING_TYPE; ++i) {
        if (i == HOLY_GRAIL_ID || !place.can_build(i) || place.HasBuilding(i, i >= 32))
            continue;
        if (CanBuy(&place, i))
            return NoMark;
        mark = MarkPoor;
    }
    return mark;
}

iconWidget* makeMark(int x, int y, int id, int frame)
{
    iconWidget* mark = new iconWidget(x, y, 0, 0, id, "tpthchk.def", frame);
    if (mark->Sprite) {
        mark->width = mark->Sprite->GetWidth();
        mark->height = mark->Sprite->GetHeight();
    }
    return mark;
}

iconWidget* findMark(const heroWindow& window, int id)
{
    for (widget* it = window.headWidget; it; it = it->nextWidget)
        if (it->id == id && it->style == widget::ICON_WIDGET)
            return static_cast<iconWidget*>(it);
    return NULL;
}

iconWidget* addMark(heroWindow& window, int id)
{
    iconWidget* mark = makeMark(0, 0, id, MarkDone);
    window.Widgets.push_back(mark);
    window.AddWidget(mark, APPEND_PRIORITY);
    mark->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
    return mark;
}

void setMark(iconWidget& mark, int id)
{
    const int frame = townMark(id);
    if (frame == NoMark) {
        mark.status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
        return;
    }
    mark.Frame = frame;
    mark.status |= widget::WIDGET_DRAWN;
}

int townInList(const playerData* player, int slot)
{
    return player && slot >= 0 && slot < player->numTowns && slot < playerData::TOWN_SLOT_COUNT
        ? player->towns[slot] : CatalogIdNone;
}

void refresh(const heroWindow& window, const widget& mark)
{
    gpWindowManager->UpdateScreen(window.x + mark.x, window.y + mark.y, mark.width, mark.height);
}

// 0x1000A290.
iconWidget* mapMark(TAdventureMapWindow& window, int which)
{
    if (which < 0 || which >= TAdventureMapWindow::NUM_TOWN_BUTTONS)
        return NULL;
    iconWidget* mark = findMark(window, FirstMark + which);
    if (!mark) {
        const widget* first = buildingHints() ? window.GetWidget(TAdventureMapWindow::TOWN_0_ID) : NULL;
        if (!first)
            return NULL;
        mark = addMark(window, FirstMark + which);
        mark->x = first->x + 32;
        mark->y = first->y + 15 + 32 * which;
    }
    const playerData* player = gpGame->GetLocalPlayer();
    const bool shown = buildingHints() && player && !gbAllBlack && player->color == giCurPlayer;
    setMark(*mark, shown && window.topTown + which < player->numTowns ?
                   listedTown(player, window.topTown + which) : CatalogIdNone);
    return mark;
}

}

void markMapTown(TAdventureMapWindow& window, int which, bool draw, bool update)
{
    const iconWidget* mark = mapMark(window, which);
    if (!mark)
        return;
    if (draw && (mark->status & widget::WIDGET_DRAWN))
        mark->Draw();
    if (update)
        refresh(window, *mark);
}

void markMapTowns(TAdventureMapWindow& window, bool draw, bool update)
{
    for (int i = 0; i < TAdventureMapWindow::NUM_TOWN_BUTTONS; ++i)
        markMapTown(window, i, draw, update);
}

// 0x1000A650, 0x1000A7D0: three rows of the list, then the picture of the town.
void markScreenTowns(TTownScreenWindow& window)
{
    if (!buildingHints())
        return;
    for (int i = 0; i <= ScreenRows; ++i) {
        const bool row = i < ScreenRows;
        const widget* picture = findMark(window, row ? TTownScreenWindow::TOWN_0_ID + i
                                                     : TTownScreenWindow::TOWN_PORTRAIT_ID);
        iconWidget* mark = findMark(window, FirstMark + i);
        if (!mark)
            mark = addMark(window, FirstMark + i);
        if (picture) {
            mark->x = picture->x + (row ? 31 : 42);
            mark->y = picture->y + (row ? 15 : 48);
        }
        const town* shown = gpTownManager->currTown;
        setMark(*mark, !picture ? CatalogIdNone : row ? townInList(gpGame->GetLocalPlayer(), window.topTown + i)
                                           : shown ? shown->id : CatalogIdNone);
    }
}

// 0x1000AA10.
void markOverviewTowns(heroWindow& window, int top)
{
    const playerData* player = gpGame->GetLocalPlayer();
    if (!buildingHints() || !player)
        return;
    for (int row = 0; row < OverviewRows; ++row) {
        const int first = OVERVIEW_ROW_FIRST_ID + row * OVERVIEW_ROW_STRIDE;
        iconWidget* mark = findMark(window, FirstMark + row);
        const widget* picture = window.GetWidget(first + OVERVIEW_TOWN_PORTRAIT_ID);
        const int id = top < 0 ? CatalogIdNone : townInList(player, top + row);
        if (id < 0 || !picture || !(picture->status & widget::WIDGET_DRAWN)) {
            if (mark)
                mark->status &= ~(widget::WIDGET_ACTIVE | widget::WIDGET_DRAWN);
            continue;
        }
        if (!mark) {
            mark = addMark(window, FirstMark + row);
            mark->x = picture->x + picture->width - mark->width;
            mark->y = picture->y + picture->height - mark->height;
        }
        const int frame = townMark(id);
        if (frame == NoMark) {
            mark->status &= ~widget::WIDGET_DRAWN;
            continue;
        }
        mark->Frame = frame;
        mark->status |= widget::WIDGET_DRAWN;
        mark->Draw();
        refresh(window, *mark);
    }
}

// 0x1000ABC0, 0x1000ACC0.
void markPicture(std::vector<widget*>& widgets, int id, int x, int y, int town)
{
    const int frame = buildingHints() ? townMark(town) : NoMark;
    if (frame == NoMark)
        return;
    iconWidget* mark = makeMark(x, y, id, frame);
    mark->x += TOWN_PORTRAIT_WIDTH - mark->width;
    mark->y += TOWN_PORTRAIT_HEIGHT - mark->height;
    widgets.push_back(mark);
}

}
