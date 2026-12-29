#ifndef HOMM3_ERA_STOCK_H
#define HOMM3_ERA_STOCK_H

class hero;
class recruitUnit;

namespace Era {
struct StockOrder;

// A panel borrows these counters for a single visit. It never writes
// to the buyer or seller. Prices and limits are the original quote.
class StockSelection {
    const StockOrder& m_quote;
    short m_initial[3];
public:
    short left[3];
    explicit StockSelection(const StockOrder& quote);
    int available(int slot) const;
    int chosen(int slot) const { return m_initial[slot] - left[slot]; }
};

bool selectingStock(const recruitUnit* window);
int stockLimit(const recruitUnit* window);
void chooseStock(hero* buyer, const StockOrder& quote, const int* types, StockSelection& selection);
}

#endif
