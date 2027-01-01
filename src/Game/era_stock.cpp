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
#include "era_stock.h"

#include <limits.h>

namespace Era {

void StockSelection::add(int unit, int count)
{
    m_units[m_pages] = unit;
    m_initial[m_pages] = left[m_pages] = short(min(count, int(SHRT_MAX)));
    ++m_pages;
}

int StockSelection::available(int page, const playerData& payer) const
{
    int count = left[page];
    for (int resource = 0; resource < NUM_RESOURCES; ++resource) {
        const int price = akCreatureTypeTraits[m_units[page]].cost[resource];
        if (price <= 0)
            continue;
        __int64 balance = payer.resources[resource];
        for (int i = 0; i < m_pages; ++i)
            balance -= __int64(chosen(i)) * akCreatureTypeTraits[m_units[i]].cost[resource];
        if (balance <= 0)
            return 0;
        if (balance / price < count)
            count = int(balance / price);
    }
    return count;
}

// Nested recruitment windows run their own ordinary settlement.
namespace {
struct ActivePanel {
    const recruitUnit* window;
    const StockSelection& selection;
    const playerData& payer;
    ActivePanel* previous;
    static ActivePanel* current;
    ActivePanel(const recruitUnit* w, const StockSelection& s, const playerData& p)
        : window(w), selection(s), payer(p), previous(current)
    {
        current = this;
    }
    ~ActivePanel() { current = previous; }
};
ActivePanel* ActivePanel::current;
}

bool selectingStock(const recruitUnit* window)
{
    return ActivePanel::current && ActivePanel::current->window == window;
}

int stockLimit(const recruitUnit* window)
{
    if (selectingStock(window)) {
        const StockSelection& selection = ActivePanel::current->selection;
        for (int page = 0; page < selection.pages(); ++page)
            if (window->numAvail == &selection.left[page])
                return selection.available(page, ActivePanel::current->payer);
    }
    return 0;
}

void chooseStock(hero& buyer, const playerData& payer, StockSelection& selection)
{
    TCreatureType units[StockSelection::Pages];
    short* left[StockSelection::Pages];
    for (int page = 0; page < StockSelection::Pages; ++page) {
        const bool used = page < selection.pages();
        units[page] = used ? TCreatureType(selection.unit(page)) : eCreatureNone;
        left[page] = used ? &selection.left[page] : NULL;
    }
    recruitUnit* window = new recruitUnit(&buyer, units[0], left[0], units[1], left[1], units[2], left[2],
                                          units[3], left[3]);
    if (!window)
        MemError();
    {
        ActivePanel active(window, selection, payer);
        gpExec->DoDialog(window);
    }
    delete window;
}

} // namespace Era
