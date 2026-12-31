#ifndef HOMM3_ERA_STOCK_H
#define HOMM3_ERA_STOCK_H

class hero;
class playerData;
class recruitUnit;

namespace Era {
// What a person picks in the recruitment window of a shop, a page for each
// creature. The window borrows these counters and never writes to the buyer
// or the seller.
class StockSelection {
public:
    enum { Pages = 4 };
    short left[Pages];

    StockSelection() : m_pages(0) {}
    void add(int unit, int count);
    int pages() const { return m_pages; }
    int unit(int page) const { return m_units[page]; }
    int chosen(int page) const { return m_initial[page] - left[page]; }
    // How many more of a page the money allows.
    int available(int page, const playerData& payer) const;
private:
    int m_pages, m_units[Pages];
    short m_initial[Pages];
};

bool selectingStock(const recruitUnit* window);
int stockLimit(const recruitUnit* window);
void chooseStock(hero& buyer, const playerData& payer, StockSelection& selection);
}

#endif
