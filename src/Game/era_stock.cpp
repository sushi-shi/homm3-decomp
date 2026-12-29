#include "platform.h"
#include "terrain.h"
#include "includes.h"
#include "game.h"
#include "global.h"
#include "hero.h"
#include "creaturetype.h"
#include "recruit.h"
#include "exec.h"
#include "misc.h"
#include "kb.h"
#include "bridge.h"
#include "era_stock.h"

#include <limits.h>

namespace Era {

StockSelection::StockSelection(const StockOrder& quote) : m_quote(quote)
{
    for (int i=0; i<3; ++i) {
        const StockOffer& offer = quote.offers[i];
        int count = offer.stock < offer.room ? offer.stock : offer.room;
        if (!offer.built || (quote.slot>=0 && quote.slot!=i))
            count = 0;
        m_initial[i] = left[i] = short(count < SHRT_MAX ? count : SHRT_MAX);
    }
}

int StockSelection::available(int slot) const
{
    if (unsigned(slot)>=3)
        return 0;
    int count = left[slot];
    for (int resource=0; resource<NUM_RESOURCES; ++resource) {
        const int price = m_quote.offers[slot].price[resource];
        if (!price)
            continue;
        __int64 balance = m_quote.wallet.resources[resource];
        for (int i=0; i<3; ++i)
            balance -= __int64(chosen(i))*m_quote.offers[i].price[resource];
        if (balance<=0)
            return 0;
        if (balance/price<count)
            count = int(balance/price);
    }
    return count;
}

// Nested recruitment windows run their own ordinary settlement.
namespace {
struct ActivePanel {
    const recruitUnit* window;
    const StockSelection& selection;
    ActivePanel* previous;
    static ActivePanel* current;
    ActivePanel(const recruitUnit* w, const StockSelection& s) : window(w), selection(s), previous(current)
    {
        current = this;
    }
    ~ActivePanel() { current = previous; }
};
ActivePanel* ActivePanel::current;
}

bool selectingStock(const recruitUnit* window)
{
    return ActivePanel::current && ActivePanel::current->window==window;
}

int stockLimit(const recruitUnit* window)
{
    if (selectingStock(window)) {
        const StockSelection& selection = ActivePanel::current->selection;
        for (int i=0; i<3; ++i)
            if (window->numAvail==&selection.left[i])
                return selection.available(i);
    }
    return 0;
}

void chooseStock(hero* buyer, const StockOrder& quote, const int* types, StockSelection& selection)
{
    const int first = quote.slot<0 ? 0 : quote.slot;
    const bool all = quote.slot<0;
    recruitUnit* window = new recruitUnit(buyer,TCreatureType(types[first]),&selection.left[first],
        all ? TCreatureType(types[1]) : eCreatureNone, all ? &selection.left[1] : NULL,
        all ? TCreatureType(types[2]) : eCreatureNone, all ? &selection.left[2] : NULL,
        eCreatureNone,NULL);
    if (!window)
        MemError();
    {
        ActivePanel active(window,selection);
        gpExec->DoDialog(window);
    }
    delete window;
}

} // namespace Era
